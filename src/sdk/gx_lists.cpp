// Arrays and display lists of models (port/sdk.h). With the change that docs/aurora.md offers, Aurora keeps them on the graphics card; without it they go there in each picture.
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>
#include <string.h>

#ifdef GX_AURORA_CALL_STATIC_DL
extern "C" {
void Gx__SetModelArray(int attr, const void* data, unsigned size, int stride, unsigned content)
{
    if (content) GXSetStaticArray((GXAttr)attr, data, size, (u8)stride, true, content);
    else GXSetArray((GXAttr)attr, data, size, (u8)stride, true);
}
void Gx__CallModelList(const void* list, unsigned size, unsigned content)
{
    if (content) GXCallStaticDisplayList(list, size, content);
    else GXCallDisplayList(list, size);
}
}
#else

// Aurora's stream of commands, in lib/gx/fifo.hpp.
namespace aurora::gx::fifo {
namespace detail {
extern uint8_t* sBufferData;
extern uint32_t sBufferSize, sBufferCapacity;
}
void write_data_grow(const void* data, uint32_t length);
void publish() noexcept;
}
using namespace aurora::gx::fifo;

namespace {
// So many bytes are worth waking the thread that reads the commands. What is left goes to it with the next draw of another kind, or the end of the picture.
enum { kWorthWaking = 16 * 1024 };
unsigned sWaiting;
}

extern "C" {
void Gx__SetModelArray(int attr, const void* data, unsigned size, int stride, unsigned) { GXSetArray((GXAttr)attr, data, size, (u8)stride, true); }

// Many small ones. The thread that reads the commands is not woken for each.
void Gx__CallModelList(const void* list, unsigned size, unsigned)
{
    GXFlush();          // only brings the settings before the list into the stream
    if (size <= detail::sBufferCapacity - detail::sBufferSize) {
        memcpy(detail::sBufferData + detail::sBufferSize, list, size);
        detail::sBufferSize += size;
    } else {
        write_data_grow(list, size);
    }
    if ((sWaiting += size) < kWorthWaking) return;
    sWaiting = 0;
    publish();
}
}
#endif
