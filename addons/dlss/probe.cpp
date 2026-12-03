#include "../../runtime/video/temporal_addon.h"
#include <nvsdk_ngx_vk.h>
#include <nvsdk_ngx_helpers.h>
#include <nvsdk_ngx_helpers_vk.h>
#include <vector>
#include <cstring>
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
struct LiveSlot {
 NVSDK_NGX_Handle* feature=nullptr;
 NVSDK_NGX_Parameter* params=nullptr;
 bool disabled=false;
 uint32_t w=0,h=0;
 uint64_t previous=0,count=0;
};
static LiveSlot liveSlots[3][5];
static void Shutdown(VkDevice device) { for(auto& row:liveSlots) for(auto& slot:row) { if(slot.feature) NVSDK_NGX_VULKAN_ReleaseFeature(slot.feature); if(slot.params) NVSDK_NGX_VULKAN_DestroyParameters(slot.params); slot={}; } Log("Shutdown: 0x%08x\n", unsigned(NVSDK_NGX_VULKAN_Shutdown1(device))); }
extern "C" __declspec(dllexport) const SbTemporalApi* SB_GetTemporalApi(uint32_t version) {
    static const SbTemporalApi api{sizeof(SbTemporalApi), Extensions, Initialize, Shutdown};
    return version == SB_TEMPORAL_ABI ? &api : nullptr;
}

 // Isolated startup smoke test. No game images, no modification of renderer state.
 // Host calls before the queue is shared with its renderer.
static int TestReconstruction(VkPhysicalDevice physical, VkDevice device,
    VkQueue queue, uint32_t family, uint32_t mode, PFN_vkGetInstanceProcAddr gipa,
    PFN_vkGetDeviceProcAddr gdpa, VkInstance instance, const VkImage* scene=nullptr, const VkImageView* views=nullptr, unsigned sceneW=0, unsigned sceneH=0)
{
    if (mode < 1 || mode > 4) return 0;
    const auto quality = mode == 1 ? NVSDK_NGX_PerfQuality_Value_DLAA :
        mode == 2 ? NVSDK_NGX_PerfQuality_Value_MaxQuality :
        mode == 3 ? NVSDK_NGX_PerfQuality_Value_Balanced : NVSDK_NGX_PerfQuality_Value_MaxPerf;
#define LOAD(n) auto n = reinterpret_cast<PFN_##n>(gdpa(device, #n)); if (!n) { Log("Missing Vulkan proc %s\n", #n); return 0; }
    LOAD(vkCreateCommandPool); LOAD(vkDestroyCommandPool); LOAD(vkAllocateCommandBuffers);
    LOAD(vkBeginCommandBuffer); LOAD(vkEndCommandBuffer); LOAD(vkResetCommandPool);
    LOAD(vkQueueSubmit); LOAD(vkQueueWaitIdle);
    LOAD(vkCreateImage); LOAD(vkDestroyImage); LOAD(vkGetImageMemoryRequirements);
    LOAD(vkAllocateMemory); LOAD(vkFreeMemory); LOAD(vkBindImageMemory);
    LOAD(vkCreateImageView); LOAD(vkDestroyImageView);
    LOAD(vkCreateBuffer); LOAD(vkDestroyBuffer); LOAD(vkGetBufferMemoryRequirements); LOAD(vkBindBufferMemory);
    LOAD(vkMapMemory); LOAD(vkUnmapMemory); LOAD(vkCmdPipelineBarrier);
    LOAD(vkCmdClearColorImage); LOAD(vkCmdCopyBufferToImage); LOAD(vkCmdCopyImageToBuffer);
#undef LOAD
    auto getMemory = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(gipa(instance,"vkGetPhysicalDeviceMemoryProperties"));
    auto getQueues = reinterpret_cast<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(gipa(instance,"vkGetPhysicalDeviceQueueFamilyProperties"));
    if (!getMemory || !getQueues) return 0;
    uint32_t nq=0; getQueues(physical,&nq,nullptr); std::vector<VkQueueFamilyProperties> qp(nq);
    getQueues(physical,&nq,qp.data());
    if (family>=nq || !(qp[family].queueFlags & VK_QUEUE_COMPUTE_BIT)) { Log("Test skipped: queue lacks compute\n"); return 0; }
    VkPhysicalDeviceMemoryProperties mp{}; getMemory(physical,&mp);
    auto alloc = [&](const VkMemoryRequirements& req,VkMemoryPropertyFlags flags,VkDeviceMemory& mem) {
        for(uint32_t i=0;i<mp.memoryTypeCount;++i)
            if ((req.memoryTypeBits&(1u<<i)) && (mp.memoryTypes[i].propertyFlags&flags)==flags) {
                VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ai.allocationSize=req.size; ai.memoryTypeIndex=i;
                return vkAllocateMemory(device,&ai,nullptr,&mem)==VK_SUCCESS;
            }
        return false;
    };
    struct Img { VkImage image{}; VkImageView view{}; VkDeviceMemory mem{}; VkFormat format{}; unsigned w{},h{}; };
    Img images[4]{};
    struct Buf { VkBuffer buffer{}; VkDeviceMemory mem{}; } upload,readback;
    VkCommandPool pool{}; VkCommandBuffer cmd{};
    NVSDK_NGX_Parameter* params=nullptr; NVSDK_NGX_Handle* feature=nullptr;
    VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    const unsigned ow=1920,oh=1080; unsigned iw=0,ih=0,mx=0,my=0,mn=0,mm=0; float sharp=0;
    bool submitted=false;
    auto image = [&](Img& o,VkFormat fmt,unsigned w,unsigned h) {
        o.format=fmt; o.w=w; o.h=h;
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ci.imageType=VK_IMAGE_TYPE_2D; ci.format=fmt;
        ci.extent={w,h,1}; ci.mipLevels=1; ci.arrayLayers=1; ci.samples=VK_SAMPLE_COUNT_1_BIT; ci.tiling=VK_IMAGE_TILING_OPTIMAL;
        ci.usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        if(vkCreateImage(device,&ci,nullptr,&o.image)!=VK_SUCCESS) return false;
        VkMemoryRequirements req{}; vkGetImageMemoryRequirements(device,o.image,&req);
        if(!alloc(req,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,o.mem)||vkBindImageMemory(device,o.image,o.mem,0)!=VK_SUCCESS) return false;
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image=o.image; vi.viewType=VK_IMAGE_VIEW_TYPE_2D; vi.format=fmt; vi.subresourceRange=range;
        return vkCreateImageView(device,&vi,nullptr,&o.view)==VK_SUCCESS;
    };
    auto buffer = [&](Buf& b,VkDeviceSize size,VkBufferUsageFlags usage) {
        VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; ci.size=size; ci.usage=usage;
        if(vkCreateBuffer(device,&ci,nullptr,&b.buffer)!=VK_SUCCESS) return false;
        VkMemoryRequirements req{}; vkGetBufferMemoryRequirements(device,b.buffer,&req);
        return alloc(req,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,b.mem)
            && vkBindBufferMemory(device,b.buffer,b.mem,0)==VK_SUCCESS;
    };
    auto begin = [&] { VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; bi.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT; return vkBeginCommandBuffer(cmd,&bi)==VK_SUCCESS; };
    auto submit = [&] {
        if(vkEndCommandBuffer(cmd)!=VK_SUCCESS) return false;
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount=1; si.pCommandBuffers=&cmd;
        if(vkQueueSubmit(queue,1,&si,VK_NULL_HANDLE)!=VK_SUCCESS) return false;
        submitted=true;
        auto r=vkQueueWaitIdle(queue); submitted=false; return r==VK_SUCCESS;
    };
    auto barrier = [&](Img& im,VkImageLayout old,VkImageLayout next,VkAccessFlags src,VkAccessFlags dst) {
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER}; b.oldLayout=old; b.newLayout=next; b.srcAccessMask=src; b.dstAccessMask=dst;
        b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED; b.image=im.image; b.subresourceRange=range;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,nullptr,0,nullptr,1,&b);
    };
    bool ok=[&]() {
        auto r=NVSDK_NGX_VULKAN_GetCapabilityParameters(&params);
        if(!NVSDK_NGX_SUCCEED(r)||!params) return false;
        r=NGX_DLSS_GET_OPTIMAL_SETTINGS(params,ow,oh,quality,&iw,&ih,&mx,&my,&mn,&mm,&sharp);
        Log("Feature test preset=%u %ux%u -> %ux%u settings=0x%08x\n",mode,iw,ih,ow,oh,unsigned(r));
        if(!NVSDK_NGX_SUCCEED(r)||!iw||!ih) return false;
        if(scene && (sceneW!=iw || sceneH!=ih)) { Log("Scene test: actual %ux%u does not match preset input %ux%u; use 720p internal for Quality or 1080p for DLAA\n",sceneW,sceneH,iw,ih); return false; }
        VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; pi.queueFamilyIndex=family;
        if(vkCreateCommandPool(device,&pi,nullptr,&pool)!=VK_SUCCESS) return false;
        VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; ai.commandPool=pool; ai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount=1;
        if(vkAllocateCommandBuffers(device,&ai,&cmd)!=VK_SUCCESS||!begin()) return false;
        NVSDK_NGX_DLSS_Create_Params cp{};
        cp.Feature.InWidth=iw; cp.Feature.InHeight=ih; cp.Feature.InTargetWidth=ow; cp.Feature.InTargetHeight=oh; cp.Feature.InPerfQualityValue=quality;
        cp.InFeatureCreateFlags=NVSDK_NGX_DLSS_Feature_Flags_MVLowRes|NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
        r=NGX_VULKAN_CREATE_DLSS_EXT1(device,cmd,1,1,&feature,params,&cp);
        Log("CreateFeature: 0x%08x handle=%p\n",unsigned(r),static_cast<void*>(feature));
        if(!NVSDK_NGX_SUCCEED(r)||!feature||!submit()) return false;
        if(vkResetCommandPool(device,pool,0)!=VK_SUCCESS) return false;
        if(!image(images[0],VK_FORMAT_R8G8B8A8_UNORM,iw,ih)||!image(images[1],VK_FORMAT_R32_SFLOAT,iw,ih)||
           !image(images[2],VK_FORMAT_R16G16_SFLOAT,iw,ih)||!image(images[3],VK_FORMAT_R8G8B8A8_UNORM,ow,oh)||
           !buffer(upload,VkDeviceSize(iw)*ih*4,VK_BUFFER_USAGE_TRANSFER_SRC_BIT)||
           !buffer(readback,VkDeviceSize(ow)*oh*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT)) { Log("Test image allocation failed\n"); return false; }
        void* mapped=nullptr;
        if(vkMapMemory(device,upload.mem,0,VK_WHOLE_SIZE,0,&mapped)!=VK_SUCCESS) return false;
        auto* pixels=static_cast<unsigned char*>(mapped);
        for(unsigned y=0;y<ih;++y) for(unsigned x=0;x<iw;++x) {
            auto* p=pixels+4*(size_t(y)*iw+x);
            unsigned v=((x/8)^(y/8))&1; p[0]=v?230:20; p[1]=static_cast<unsigned char>(255ull*x/iw); p[2]=v?40:210; p[3]=255;
        }
        vkUnmapMemory(device,upload.mem);
        if(!begin()) return false;
        for(auto& im:images) barrier(im,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferImageCopy copy{}; copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}; copy.imageExtent={iw,ih,1};
        vkCmdCopyBufferToImage(cmd,upload.buffer,images[0].image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        VkClearColorValue depth{}; depth.float32[0]=0.5f; VkClearColorValue zero{};
        vkCmdClearColorImage(cmd,images[1].image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&depth,1,&range);
        vkCmdClearColorImage(cmd,images[2].image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&zero,1,&range);
        vkCmdClearColorImage(cmd,images[3].image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&zero,1,&range);
        for(auto& im:images) barrier(im,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
        NVSDK_NGX_Resource_VK resources[4]{};
        for(unsigned i=0;i<4;++i) resources[i]=NVSDK_NGX_Create_ImageView_Resource_VK(images[i].view,images[i].image,range,images[i].format,images[i].w,images[i].h,i==3);
        if(scene)
        {
            resources[0]=NVSDK_NGX_Create_ImageView_Resource_VK(views[0],scene[0],range,VK_FORMAT_R8G8B8A8_UNORM,iw,ih,false);
            resources[1]=NVSDK_NGX_Create_ImageView_Resource_VK(views[1],scene[1],range,VK_FORMAT_R32_SFLOAT,iw,ih,false);
            resources[2]=NVSDK_NGX_Create_ImageView_Resource_VK(views[2],scene[2],range,VK_FORMAT_R16G16_SFLOAT,iw,ih,false);
            Log("Evaluating actual pre-composite game color, decoded depth and motion\n");
        }
        NVSDK_NGX_VK_DLSS_Eval_Params ep{}; ep.Feature.pInColor=&resources[0]; ep.Feature.pInOutput=&resources[3];
        ep.pInDepth=&resources[1]; ep.pInMotionVectors=&resources[2]; ep.InRenderSubrectDimensions={iw,ih}; ep.InReset=1; ep.InMVScaleX=ep.InMVScaleY=1; ep.InPreExposure=ep.InExposureScale=1;
        r=NGX_VULKAN_EVALUATE_DLSS_EXT(cmd,feature,params,&ep);
        Log("EvaluateFeature: 0x%08x\n",unsigned(r));
        if(!NVSDK_NGX_SUCCEED(r)) return false;
        barrier(images[3],VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
        copy.imageExtent={ow,oh,1}; vkCmdCopyImageToBuffer(cmd,images[3].image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.buffer,1,&copy);
        VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER}; mb.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; mb.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&mb,0,nullptr,0,nullptr);
        if(!submit()) return false;
        if(vkMapMemory(device,readback.mem,0,VK_WHOLE_SIZE,0,&mapped)!=VK_SUCCESS) return false;
        auto* data=static_cast<unsigned char*>(mapped); unsigned nonzero=0;
        for(size_t i=0;i<size_t(ow)*oh;++i) if(data[4*i]||data[4*i+1]||data[4*i+2]) ++nonzero;
        FILE* out=fopen(scene?"DLSS-scene.ppm":"DLSS-test.ppm","wb");
        if(out) { fprintf(out,"P6\n%u %u\n255\n",ow,oh); for(size_t i=0;i<size_t(ow)*oh;++i) fwrite(data+4*i,1,3,out); fclose(out); }
        vkUnmapMemory(device,readback.mem);
        Log("Synthetic output: %u nonblack pixels; PPM %s\n",nonzero,out?"written":"not written");
        return nonzero>0;
    }();
    if(submitted) vkQueueWaitIdle(queue);
    if(pool) vkDestroyCommandPool(device,pool,nullptr);
    if(feature) Log("ReleaseFeature: 0x%08x\n",unsigned(NVSDK_NGX_VULKAN_ReleaseFeature(feature)));
    if(params) NVSDK_NGX_VULKAN_DestroyParameters(params);
    for(auto& im:images) { if(im.view) vkDestroyImageView(device,im.view,nullptr); if(im.image) vkDestroyImage(device,im.image,nullptr); if(im.mem) vkFreeMemory(device,im.mem,nullptr); }
    for(auto* b:{&upload,&readback}) { if(b->buffer) vkDestroyBuffer(device,b->buffer,nullptr); if(b->mem) vkFreeMemory(device,b->mem,nullptr); }
    Log("%s reconstruction test: %s (game rendering unchanged)\n",scene?"Gameplay scene":"Synthetic",ok?"PASS":"FAIL");
    return ok?1:0;
}

extern "C" __declspec(dllexport) int SB_TestReconstruction(VkPhysicalDevice physical,VkDevice device,VkQueue queue,uint32_t family,uint32_t mode,PFN_vkGetInstanceProcAddr gipa,PFN_vkGetDeviceProcAddr gdpa,VkInstance instance)
{ return TestReconstruction(physical,device,queue,family,mode,gipa,gdpa,instance); }
extern "C" __declspec(dllexport) int SB_TestScene(VkPhysicalDevice physical,VkDevice device,VkQueue queue,uint32_t family,PFN_vkGetInstanceProcAddr gipa,PFN_vkGetDeviceProcAddr gdpa,VkInstance instance,
 VkImage color,VkImageView cv,VkImage depth,VkImageView dv,VkImage motion,VkImageView mv,uint32_t w,uint32_t h,uint32_t mode)
{
 const VkImage images[]={color,depth,motion}; const VkImageView views[]={cv,dv,mv};
 return TestReconstruction(physical,device,queue,family,mode,gipa,gdpa,instance,images,views,w,h);
}

extern "C" __declspec(dllexport) int SB_QueryOptimal(uint32_t mode,uint32_t ow,uint32_t oh,uint32_t* w,uint32_t* h)
{
 if(mode<1 || mode>4 || !w || !h) return 0;
 const auto quality=mode==1?NVSDK_NGX_PerfQuality_Value_DLAA:mode==2?NVSDK_NGX_PerfQuality_Value_MaxQuality:mode==3?NVSDK_NGX_PerfQuality_Value_Balanced:NVSDK_NGX_PerfQuality_Value_MaxPerf;
 NVSDK_NGX_Parameter* params=nullptr;
 auto r=NVSDK_NGX_VULKAN_GetCapabilityParameters(&params);
 if(!NVSDK_NGX_SUCCEED(r)||!params) return 0;
 unsigned mx=0,my=0,mn=0,mm=0;float sharp=0;
 r=NGX_DLSS_GET_OPTIMAL_SETTINGS(params,ow,oh,quality,w,h,&mx,&my,&mn,&mm,&sharp);
 NVSDK_NGX_VULKAN_DestroyParameters(params);
 Log("Optimal mode %u: %ux%u -> %ux%u (0x%08x)\n",mode,*w,*h,ow,oh,unsigned(r));
 return NVSDK_NGX_SUCCEED(r) && *w && *h;
}

extern "C" __declspec(dllexport) int SB_RecordLiveJitterSized(VkDevice device,VkCommandBuffer cmd,
 VkImage color,VkImageView cv,VkImage depth,VkImageView dv,VkImage motion,VkImageView mv,
 VkImage output,VkImageView ov,uint32_t w,uint32_t h,uint32_t mode,uint32_t ow,uint32_t oh,uint64_t frame,float jitterX,float jitterY)
{
 if(mode<1 || mode>4) return 0;
 const unsigned index=ow==1920&&oh==1080?0:ow==2560&&oh==1440?1:ow==3840&&oh==2160?2:3;
 if(index>=3) return 0;
 auto& slot=liveSlots[index][mode];
 auto& liveFeature=slot.feature; auto& liveParams=slot.params;
 auto& disabled=slot.disabled; auto& previous=slot.previous; auto& count=slot.count;
 if(disabled) return 0;
 const auto quality=mode==1?NVSDK_NGX_PerfQuality_Value_DLAA:mode==2?NVSDK_NGX_PerfQuality_Value_MaxQuality:mode==3?NVSDK_NGX_PerfQuality_Value_Balanced:NVSDK_NGX_PerfQuality_Value_MaxPerf;
 if(liveFeature && (w!=slot.w||h!=slot.h)) return 0;
 if(!liveFeature)
 {
  auto r=NVSDK_NGX_VULKAN_GetCapabilityParameters(&liveParams);
  if(!NVSDK_NGX_SUCCEED(r)||!liveParams){disabled=true;return 0;}
  unsigned iw=0,ih=0,mx=0,my=0,mn=0,mm=0;float sharp=0;
  r=NGX_DLSS_GET_OPTIMAL_SETTINGS(liveParams,ow,oh,quality,&iw,&ih,&mx,&my,&mn,&mm,&sharp);
  if(!NVSDK_NGX_SUCCEED(r)||w!=iw||h!=ih){Log("Live input mismatch %ux%u expected %ux%u\n",w,h,iw,ih);disabled=true;return 0;}
  NVSDK_NGX_DLSS_Create_Params cp{};cp.Feature.InWidth=w;cp.Feature.InHeight=h;cp.Feature.InTargetWidth=ow;cp.Feature.InTargetHeight=oh;cp.Feature.InPerfQualityValue=quality;
  cp.InFeatureCreateFlags=NVSDK_NGX_DLSS_Feature_Flags_MVLowRes|NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
  r=NGX_VULKAN_CREATE_DLSS_EXT1(device,cmd,1,1,&liveFeature,liveParams,&cp);
  Log("Live CreateFeature: 0x%08x %ux%u -> %ux%u\n",unsigned(r),w,h,ow,oh);
  if(!NVSDK_NGX_SUCCEED(r)||!liveFeature){disabled=true;return 0;}
  slot.w=w;slot.h=h;
  // Creation is recorded in this submission; evaluate beginning next frame.
  return 0;
 }
 VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
 auto rc=NVSDK_NGX_Create_ImageView_Resource_VK(cv,color,range,VK_FORMAT_R8G8B8A8_UNORM,w,h,false);
 auto rd=NVSDK_NGX_Create_ImageView_Resource_VK(dv,depth,range,VK_FORMAT_R32_SFLOAT,w,h,false);
 auto rm=NVSDK_NGX_Create_ImageView_Resource_VK(mv,motion,range,VK_FORMAT_R16G16_SFLOAT,w,h,false);
 auto ro=NVSDK_NGX_Create_ImageView_Resource_VK(ov,output,range,VK_FORMAT_R8G8B8A8_UNORM,ow,oh,true);
 NVSDK_NGX_VK_DLSS_Eval_Params ep{};ep.Feature.pInColor=&rc;ep.Feature.pInOutput=&ro;ep.pInDepth=&rd;ep.pInMotionVectors=&rm;
 ep.InJitterOffsetX=jitterX;ep.InJitterOffsetY=jitterY;
 ep.InRenderSubrectDimensions={w,h};ep.InReset=(!count||frame!=previous+1);ep.InMVScaleX=ep.InMVScaleY=1;ep.InPreExposure=ep.InExposureScale=1;
 auto r=NGX_VULKAN_EVALUATE_DLSS_EXT(cmd,liveFeature,liveParams,&ep);
 if(!NVSDK_NGX_SUCCEED(r)){Log("Live Evaluate failed: 0x%08x\n",unsigned(r));disabled=true;return 0;}
 previous=frame;++count;if(count==1||count%120==0)Log("Live Evaluate success: %llu frames, game frame %llu\n",(unsigned long long)count,(unsigned long long)frame);
 return 1;
}
