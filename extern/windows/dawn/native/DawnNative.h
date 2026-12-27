#pragma once
// In place of the header of Dawn, for Windows. Dawn is a DLL made with MSVC, whose C++ names and layouts are not those of this program.
// Aurora takes one structure from this header; here it has the layout of MSVC: the first member begins behind the padding of the base.
#include <webgpu/webgpu_cpp.h>
#include <stddef.h>

namespace dawn::platform { class Platform; }

namespace dawn::native {
enum BackendValidationLevel { Full, Partial, Disabled };

struct DawnInstanceDescriptor : wgpu::ChainedStruct {
    DawnInstanceDescriptor() { sType = wgpu::SType::DawnInstanceDescriptor; }
    alignas(wgpu::ChainedStruct) uint32_t additionalRuntimeSearchPathsCount = 0;
    const char* const* additionalRuntimeSearchPaths = nullptr;
    platform::Platform* platform = nullptr;
    BackendValidationLevel backendValidationLevel = BackendValidationLevel::Disabled;
    bool beginCaptureOnStartup = false;
    WGPULoggingCallbackInfo loggingCallbackInfo = WGPU_LOGGING_CALLBACK_INFO_INIT;

    void SetLoggingCallback(void (*callback)(wgpu::LoggingType, wgpu::StringView))
    {
        loggingCallbackInfo.callback = [](WGPULoggingType type, WGPUStringView message, void* function, void*) {
            reinterpret_cast<void (*)(wgpu::LoggingType, wgpu::StringView)>(function)(static_cast<wgpu::LoggingType>(type), message);
        };
        loggingCallbackInfo.userdata1 = reinterpret_cast<void*>(callback);
    }
};
}
