// Display lists of models (port/sdk.h).
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>
#include <string.h>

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
void Gx__CallList(const void* list, unsigned size)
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
