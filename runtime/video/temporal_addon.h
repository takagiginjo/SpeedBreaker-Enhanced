// Versioned C-compatible boundary: host owns Vulkan objects; DLL owns NGX.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <vulkan/vulkan.h>
#include <cstdint>
inline constexpr uint32_t SB_TEMPORAL_ABI = 1;
struct SbTemporalApi {
    uint32_t size;
    int (*extensions)(unsigned int*, const char***, unsigned int*, const char***);
    int (*initialize)(VkInstance, VkPhysicalDevice, VkDevice, PFN_vkGetInstanceProcAddr, PFN_vkGetDeviceProcAddr);
    void (*shutdown)(VkDevice);
};
using SbGetTemporalApi = const SbTemporalApi* (*)(uint32_t);
