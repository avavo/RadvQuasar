/* API-policy audit only: no Wine, frame-rate claims or driver installation. */
#define main quasar_legacy_ahb_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "../docs/level2-20260929/tools/vk_ahb_probe.c"
#pragma clang diagnostic pop
#undef main

static void fd_exporter(int fd)
{
    char path[64],line[256];
    snprintf(path,sizeof(path),"/proc/self/fdinfo/%d",fd);
    FILE *file=fopen(path,"r");
    if(!file){printf("FDINFO unavailable errno=%d\n",errno);return;}
    while(fgets(line,sizeof(line),file))if(!strncmp(line,"exp_name:",9))printf("FDINFO %s",line);
    fclose(file);
}

static void fd_query(const char *name,int fd)
{
    if(!have_dmabuf || !vkGetMemoryFdPropertiesKHR){printf("SKIP case=%s missing_memory_fd_extension\n",name);return;}
    fd_exporter(fd);
    VkMemoryFdPropertiesKHR fp={.sType=VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR};
    VkResult r=vkGetMemoryFdPropertiesKHR(dev,VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,fd,&fp);
    uint32_t host=0;
    if(r==VK_SUCCESS)for(uint32_t i=0;i<mp.memoryTypeCount;i++)if((fp.memoryTypeBits&(1u<<i)) && (mp.memoryTypes[i].propertyFlags&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))host|=1u<<i;
    printf("POLICY case=%s result=%d memoryTypeBits=0x%x hostVisibleBits=0x%x\n",name,r,fp.memoryTypeBits,host);
}

static void foreign_heap(const char *heap)
{
    int hfd=open(heap,O_RDONLY|O_CLOEXEC);
    if(hfd<0){printf("SKIP case=%s open_errno=%d\n",heap,errno);return;}
    struct dma_heap_allocation_data allocation={.len=65536,.fd_flags=O_RDWR|O_CLOEXEC};
    if(ioctl(hfd,DMA_HEAP_IOCTL_ALLOC,&allocation)<0){printf("SKIP case=%s ioctl_errno=%d\n",heap,errno);close(hfd);return;}
    fd_query(heap,(int)allocation.fd);
    close((int)allocation.fd);close(hfd);
}

static void export_native(const char *name,VkExternalMemoryHandleTypeFlagBits type)
{
    if((type==VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID && !have_ahb) ||
       (type!=VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID && !have_extfd)){
        printf("SKIP case=%s missing_extension\n",name);return;
    }
    VkExternalMemoryBufferCreateInfo external={.sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,.handleTypes=type};
    VkBufferCreateInfo bi={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.pNext=&external,.size=65536,.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VkBuffer buffer;
    VkResult r=vkCreateBuffer(dev,&bi,NULL,&buffer);
    if(r){printf("POLICY case=%s create_buffer=%d\n",name,r);return;}
    VkMemoryRequirements mr;vkGetBufferMemoryRequirements(dev,buffer,&mr);
    uint32_t index=find_type(mr.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0);
    if(index==UINT32_MAX){printf("SKIP case=%s no_host_visible_type\n",name);vkDestroyBuffer(dev,buffer,NULL);return;}
    VkMemoryDedicatedAllocateInfo dedicated={.sType=VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,.buffer=buffer};
    VkExportMemoryAllocateInfo ex={.sType=VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO,.pNext=&dedicated,.handleTypes=type};
    VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=&ex,.allocationSize=mr.size,.memoryTypeIndex=index};
    VkDeviceMemory memory=VK_NULL_HANDLE;
    r=vkAllocateMemory(dev,&ai,NULL,&memory);
    printf("POLICY case=%s allocate=%d memoryType=%u flags=0x%x\n",name,r,index,mp.memoryTypes[index].propertyFlags);
    if(r==VK_SUCCESS){
        if(type==VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID){
            VkMemoryGetAndroidHardwareBufferInfoANDROID info={.sType=VK_STRUCTURE_TYPE_MEMORY_GET_ANDROID_HARDWARE_BUFFER_INFO_ANDROID,.memory=memory};
            AHardwareBuffer *ahb=NULL;
            r=vkGetMemoryAndroidHardwareBufferANDROID(dev,&info,&ahb);
            printf("POLICY case=%s get_handle=%d\n",name,r);
            if(ahb)AHardwareBuffer_release(ahb);
        }else{
            VkMemoryGetFdInfoKHR info={.sType=VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR,.memory=memory,.handleType=type};
            int fd=-1;r=vkGetMemoryFdKHR(dev,&info,&fd);
            printf("POLICY case=%s get_handle=%d\n",name,r);
            if(fd>=0){
                if(type==VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT)fd_query(name,fd);
                close(fd);
            }
        }
        vkFreeMemory(dev,memory,NULL);
    }
    vkDestroyBuffer(dev,buffer,NULL);
}

int main(int argc,char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if(argc!=2){printf("usage: vk-p71e-memory-audit <icd.so|system>\n");return 2;}
    if(load_driver(!strcmp(argv[1],"system")?"--system":"--lib",argv[1]) || init_vulkan())return 1;
    foreign_heap("/dev/dma_heap/system-uncached");
    foreign_heap("/dev/dma_heap/system");
    export_native("owned_dma_buf",VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT);
    export_native("opaque_fd",VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT);
    export_native("ahb_host_visible",VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID);
    printf("memory_policy_audit=COLLECTED gpu_submitted=0 fps_proven=0\n");
    return 0;
}
