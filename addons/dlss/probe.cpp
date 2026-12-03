#include "../../runtime/video/temporal_addon.h"
#include <nvsdk_ngx_vk.h>
#include <nvsdk_ngx_helpers.h>
#include <cstdio>
#include <cstdarg>
static void Log(const char* format, ...) {
    FILE* f = fopen("DLSS.log", "a");
    if (!f) return;
    va_list args; va_start(args, format); vfprintf(f, format, args); va_end(args); fclose(f);
}
static int Extensions(unsigned int* ic, const char*** ie, unsigned int* dc, const char*** de) {
    Log("\n[DLSS] ABI 1 probe 02: capability and optimal dimensions (no image evaluation)\n");
    auto r = NVSDK_NGX_VULKAN_RequiredExtensions(ic, ie, dc, de);
    Log("RequiredExtensions: 0x%08x\n", unsigned(r));
    if (!NVSDK_NGX_SUCCEED(r)) return 0;
    for (unsigned i=0;i<*ic;++i) Log("instance extension: %s\n", (*ie)[i]);
    for (unsigned i=0;i<*dc;++i) Log("device extension: %s\n", (*de)[i]);
    return 1;
}
static int Initialize(VkInstance instance, VkPhysicalDevice physical, VkDevice device, PFN_vkGetInstanceProcAddr gipa, PFN_vkGetDeviceProcAddr gdpa) {
    auto r = NVSDK_NGX_VULKAN_Init_with_ProjectID("f28861d3-94c8-4e61-9fab-96f723421b51", NVSDK_NGX_ENGINE_TYPE_CUSTOM,
        "SpeedBreaker Experimental", L".", instance, physical, device, gipa, gdpa);
    Log("NGX init: 0x%08x\n", unsigned(r));
    if (!NVSDK_NGX_SUCCEED(r)) return 0;
    NVSDK_NGX_Parameter* p = nullptr;
    r = NVSDK_NGX_VULKAN_GetCapabilityParameters(&p);
    Log("Capability query: 0x%08x\n", unsigned(r));
    if (NVSDK_NGX_SUCCEED(r) && p) {
        int available = 0;
        auto status = p->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &available);
        Log("SuperSampling available=%d query=0x%08x\n", available, unsigned(status));
        if (NVSDK_NGX_SUCCEED(status) && available)
        {
            struct Mode { const char* name; NVSDK_NGX_PerfQuality_Value value; };
            const Mode modes[] = {
                {"DLAA", NVSDK_NGX_PerfQuality_Value_DLAA},
                {"Quality", NVSDK_NGX_PerfQuality_Value_MaxQuality},
                {"Balanced", NVSDK_NGX_PerfQuality_Value_Balanced},
                {"Performance", NVSDK_NGX_PerfQuality_Value_MaxPerf}
            };
            const unsigned sizes[][2] = {{1920,1080},{2560,1440},{3840,2160}};
            for (const auto& size : sizes)
                for (const auto& mode : modes)
                {
                    unsigned w=0,h=0,maxW=0,maxH=0,minW=0,minH=0;
                    float sharpness=0;
                    auto q=NGX_DLSS_GET_OPTIMAL_SETTINGS(p,size[0],size[1],mode.value,
                        &w,&h,&maxW,&maxH,&minW,&minH,&sharpness);
                    Log("%s %ux%u: status=0x%08x optimal=%ux%u min=%ux%u max=%ux%u\n",
                        mode.name,size[0],size[1],unsigned(q),w,h,minW,minH,maxW,maxH);
                }
        }
        NVSDK_NGX_VULKAN_DestroyParameters(p);
    }
    return 1;
}
static void Shutdown(VkDevice device) { Log("Shutdown: 0x%08x\n", unsigned(NVSDK_NGX_VULKAN_Shutdown1(device))); }
extern "C" __declspec(dllexport) const SbTemporalApi* SB_GetTemporalApi(uint32_t version) {
    static const SbTemporalApi api{sizeof(SbTemporalApi), Extensions, Initialize, Shutdown};
    return version == SB_TEMPORAL_ABI ? &api : nullptr;
}
