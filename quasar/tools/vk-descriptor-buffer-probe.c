#define main quasar_level1_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

static PFN_vkGetBufferDeviceAddress buffer_address;
static PFN_vkGetDescriptorSetLayoutSizeEXT layout_size;
static PFN_vkGetDescriptorSetLayoutBindingOffsetEXT binding_offset;
static PFN_vkGetDescriptorEXT get_descriptor;
static PFN_vkCmdBindDescriptorBuffersEXT bind_buffers;
static PFN_vkCmdSetDescriptorBufferOffsetsEXT set_offsets;
static PFN_vkCreateComputePipelines create_compute;
static PFN_vkCmdDispatch dispatch;
static VkPhysicalDeviceDescriptorBufferPropertiesEXT descriptor_props;
static PFN_vkGetMemoryFdKHR get_memory_fd;
static bool opaque_heap;

static int init_descriptor_probe(const char *driver, bool descriptor_buffer)
{
    bool system=!strcmp(driver,"system");
    bool loader=!strncmp(driver,"loader:",7);
    void *lib=dlopen(system?"libvulkan.so":loader?driver+7:driver,RTLD_NOW|RTLD_LOCAL);
    if(!lib){printf("FAIL dlopen %s\n",dlerror());return 1;}
    gipa=(PFN_vkGetInstanceProcAddr)dlsym(lib,system||loader?"vkGetInstanceProcAddr":"vk_icdGetInstanceProcAddr");
    if(!gipa)return 1;
    p_vkCreateInstance=(PFN_vkCreateInstance)gipa(NULL,"vkCreateInstance");
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="quasar-descriptor-buffer",.apiVersion=VK_API_VERSION_1_2};
    VkInstanceCreateInfo ici={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
    VKC(p_vkCreateInstance(&ici,NULL,&inst));
#define ILOAD(n) n=(PFN_##n)gipa(inst,#n); if(!n)return 1;
    INST_FUNCS(ILOAD)
#undef ILOAD
    uint32_t count=1;
    VkResult status=vkEnumeratePhysicalDevices(inst,&count,&phys);
    if((status!=VK_SUCCESS && status!=VK_INCOMPLETE)||!count)return 1;
    vkGetPhysicalDeviceProperties(phys,&props);
    vkGetPhysicalDeviceMemoryProperties(phys,&memprops);
    PFN_vkGetPhysicalDeviceFeatures2 get_features=(PFN_vkGetPhysicalDeviceFeatures2)gipa(inst,"vkGetPhysicalDeviceFeatures2");
    PFN_vkGetPhysicalDeviceProperties2 get_properties=(PFN_vkGetPhysicalDeviceProperties2)gipa(inst,"vkGetPhysicalDeviceProperties2");
    PFN_vkEnumerateDeviceExtensionProperties enumerate=(PFN_vkEnumerateDeviceExtensionProperties)gipa(inst,"vkEnumerateDeviceExtensionProperties");
    if(!get_features || !get_properties || !enumerate)return 1;
    VkExtensionProperties extensions[512];count=ARRAY_LEN(extensions);
    VKC(enumerate(phys,NULL,&count,extensions));
    bool advertised=false;
    bool external_fd=false;
    for(uint32_t i=0;i<count;i++){
        advertised|=!strcmp(extensions[i].extensionName,"VK_EXT_descriptor_buffer");
        external_fd|=!strcmp(extensions[i].extensionName,"VK_KHR_external_memory_fd");
    }
    if(opaque_heap && !external_fd){printf("SKIP external memory fd absent\n");return 3;}
    if(descriptor_buffer && !advertised){printf("SKIP descriptor_buffer extension absent device=%s\n",props.deviceName);return 3;}
    VkPhysicalDeviceDescriptorBufferFeaturesEXT db={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT};
    VkPhysicalDeviceVulkan12Features v12={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,.pNext=advertised?&db:NULL};
    VkPhysicalDeviceFeatures2 features={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&v12};
    get_features(phys,&features);
    if(!v12.bufferDeviceAddress || (descriptor_buffer && !db.descriptorBuffer)){printf("SKIP required feature absent\n");return 3;}
    descriptor_props=(VkPhysicalDeviceDescriptorBufferPropertiesEXT){.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_PROPERTIES_EXT};
    VkPhysicalDeviceProperties2 properties={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=descriptor_buffer?&descriptor_props:NULL};
    get_properties(phys,&properties);
    VkQueueFamilyProperties families[16];count=ARRAY_LEN(families);
    vkGetPhysicalDeviceQueueFamilyProperties(phys,&count,families);qfam=~0u;
    for(uint32_t i=0;i<count;i++)if((families[i].queueFlags&(VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT))==(VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT)){qfam=i;break;}
    if(qfam==~0u)return 3;
    float priority=1;
    VkDeviceQueueCreateInfo qi={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=qfam,.queueCount=1,.pQueuePriorities=&priority};
    db=(VkPhysicalDeviceDescriptorBufferFeaturesEXT){.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT,.descriptorBuffer=VK_TRUE};
    v12=(VkPhysicalDeviceVulkan12Features){.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,.pNext=descriptor_buffer?&db:NULL,.bufferDeviceAddress=VK_TRUE};
    const char *enabled[2];uint32_t enabled_count=0;
    if(descriptor_buffer)enabled[enabled_count++]="VK_EXT_descriptor_buffer";
    if(opaque_heap)enabled[enabled_count++]="VK_KHR_external_memory_fd";
    VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=&v12,.queueCreateInfoCount=1,.pQueueCreateInfos=&qi,.enabledExtensionCount=enabled_count,.ppEnabledExtensionNames=enabled};
    VKC(vkCreateDevice(phys,&di,NULL,&dev));
#define DLOAD(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n); if(!n)return 1;
    DEV_FUNCS(DLOAD)
#undef DLOAD
#define EXTRA(v,n) v=(PFN_##n)vkGetDeviceProcAddr(dev,#n)
    EXTRA(buffer_address,vkGetBufferDeviceAddress);EXTRA(create_compute,vkCreateComputePipelines);EXTRA(dispatch,vkCmdDispatch);
    EXTRA(layout_size,vkGetDescriptorSetLayoutSizeEXT);EXTRA(binding_offset,vkGetDescriptorSetLayoutBindingOffsetEXT);
    EXTRA(get_descriptor,vkGetDescriptorEXT);EXTRA(bind_buffers,vkCmdBindDescriptorBuffersEXT);EXTRA(set_offsets,vkCmdSetDescriptorBufferOffsetsEXT);
    EXTRA(get_memory_fd,vkGetMemoryFdKHR);
#undef EXTRA
    if(!buffer_address || !create_compute || !dispatch)return 1;
    if(descriptor_buffer && (!layout_size || !binding_offset || !get_descriptor || !bind_buffers || !set_offsets))return 1;
    if(opaque_heap && !get_memory_fd)return 1;
    vkGetDeviceQueue(dev,qfam,0,&queue);
    VkCommandPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=qfam};
    VKC(vkCreateCommandPool(dev,&pool,NULL,&cpool));
    printf("DEVICE name=%s mode=%s\n",props.deviceName,descriptor_buffer?"buffer":"sets");
    return 0;
}

static Buf address_buffer(VkDeviceSize size, VkBufferUsageFlags usage)
{
    Buf b={.size=size};
    bool external=opaque_heap && (usage&VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT);
    VkExternalMemoryBufferCreateInfo external_info={.sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,.handleTypes=VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
    VkBufferCreateInfo ci={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.pNext=external?&external_info:NULL,.size=size,.usage=usage|VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    VKC(vkCreateBuffer(dev,&ci,NULL,&b.buf));
    VkMemoryRequirements req;vkGetBufferMemoryRequirements(dev,b.buf,&req);
    uint32_t type=~0u;
    for(uint32_t i=0;i<memprops.memoryTypeCount;i++)if((req.memoryTypeBits&(1u<<i)) && (memprops.memoryTypes[i].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))==(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){type=i;break;}
    if(type==~0u){printf("%s no coherent memory types=0x%x\n",external?"SKIP":"FAIL",req.memoryTypeBits);exit(external?3:1);}
    VkMemoryDedicatedAllocateInfo dedicated={.sType=VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,.buffer=b.buf};
    VkExportMemoryAllocateInfo export_info={.sType=VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO,.pNext=&dedicated,.handleTypes=VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
    VkMemoryAllocateFlagsInfo flags={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,.pNext=external?&export_info:NULL,.flags=VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=&flags,.allocationSize=req.size,.memoryTypeIndex=type};
    VKC(vkAllocateMemory(dev,&ai,NULL,&b.mem));VKC(vkBindBufferMemory(dev,b.buf,b.mem,0));
    VKC(vkMapMemory(dev,b.mem,0,VK_WHOLE_SIZE,0,(void**)&b.map));memset(b.map,0xa5,(size_t)size);
    VkBufferDeviceAddressInfo info={.sType=VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,.buffer=b.buf};
    VkDeviceAddress address=buffer_address(dev,&info);
    if(!address){printf("FAIL zero BDA\n");exit(1);}
    printf("BUFFER usage=0x%x type=%u bits=0x%x bytes=%llu va=0x%llx\n",usage,type,req.memoryTypeBits,(unsigned long long)size,(unsigned long long)address);
    return b;
}

static VkDeviceAddress address_of(Buf b)
{
    VkBufferDeviceAddressInfo info={.sType=VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,.buffer=b.buf};
    return buffer_address(dev,&info);
}

static unsigned check_guards(Buf b, size_t offset, size_t size)
{
    unsigned wrong=0;
    for(size_t i=0;i<b.size;i++)if((i<offset || i>=offset+size) && b.map[i]!=0xa5)wrong++;
    return wrong;
}

static Buf import_heap(Buf original)
{
    VkMemoryGetFdInfoKHR fi={.sType=VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR,.memory=original.mem,.handleType=VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
    int fd=-1;VKC(get_memory_fd(dev,&fi,&fd));
    if(fd<0)exit(1);
    Buf b={.size=original.size};
    VkExternalMemoryBufferCreateInfo external={.sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,.handleTypes=VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
    VkBufferCreateInfo ci={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.pNext=&external,.size=b.size,.usage=VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT|VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    VKC(vkCreateBuffer(dev,&ci,NULL,&b.buf));
    VkMemoryRequirements req;vkGetBufferMemoryRequirements(dev,b.buf,&req);
    uint32_t type=~0u;
    for(uint32_t i=0;i<memprops.memoryTypeCount;i++)if((req.memoryTypeBits&(1u<<i)) && (memprops.memoryTypes[i].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))==(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){type=i;break;}
    if(type==~0u)exit(1);
    VkMemoryDedicatedAllocateInfo dedicated={.sType=VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,.buffer=b.buf};
    VkImportMemoryFdInfoKHR import={.sType=VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR,.pNext=&dedicated,.handleType=VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT,.fd=fd};
    VkMemoryAllocateFlagsInfo flags={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,.pNext=&import,.flags=VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=&flags,.allocationSize=req.size,.memoryTypeIndex=type};
    VkResult status=vkAllocateMemory(dev,&ai,NULL,&b.mem);
    if(status!=VK_SUCCESS){close(fd);printf("FAIL opaque heap import=%d\n",status);exit(1);}
    VKC(vkBindBufferMemory(dev,b.buf,b.mem,0));VKC(vkMapMemory(dev,b.mem,0,VK_WHOLE_SIZE,0,(void**)&b.map));
    VkDeviceAddress before=address_of(original),after=address_of(b);
    printf("OPAQUE_HEAP type=%u original=0x%llx imported=0x%llx\n",type,(unsigned long long)before,(unsigned long long)after);
    if((before>>32)!=(after>>32)){
        printf("opaque_descriptor_address=FAIL high32_changed=1 submit_attempted=0\n");
        exit(1);
    }
    if(memcmp(original.map,b.map,(size_t)b.size)){printf("FAIL opaque mapping alias\n");exit(1);}
    return b;
}

int main(int argc, char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if((argc!=4 && argc!=5) || (strcmp(argv[3],"sets") && strcmp(argv[3],"buffer"))){printf("usage: probe <icd|system> <spv_dir> <sets|buffer> [image1|image64|opaque]\n");return 2;}
    opaque_heap=argc==5 && !strcmp(argv[4],"opaque");
    if(opaque_heap && strcmp(argv[3],"buffer"))return 2;
    bool image_mode=argc==5 && !opaque_heap;
    if(image_mode && strcmp(argv[4],"image1") && strcmp(argv[4],"image64"))return 2;
    bool db=!strcmp(argv[3],"buffer");spv_dir=argv[2];
    int status=init_descriptor_probe(argv[1],db);if(status)return status;
    enum {G=256,N=64,HEAP=4*1024*1024};
    Buf input=address_buffer(G+N*4+G,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf output=address_buffer(G+N*4+G,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    uint32_t *idata=(uint32_t*)(input.map+G),*odata=(uint32_t*)(output.map+G);
    for(uint32_t i=0;i<N;i++)idata[i]=0x12340000u+i;
    Img image={0};
    if(image_mode){
        VkFormatProperties fp;vkGetPhysicalDeviceFormatProperties(phys,VK_FORMAT_R32_UINT,&fp);
        if(!(fp.optimalTilingFeatures&VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT)){printf("SKIP R32_UINT storage image\n");return 3;}
        image=img_new(VK_FORMAT_R32_UINT,1,1,1,1,VK_SAMPLE_COUNT_1_BIT,VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        VkImageViewCreateInfo view={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=image.img,.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=VK_FORMAT_R32_UINT,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
        VKC(vkCreateImageView(dev,&view,NULL,&image.view));
        if(!image.view){printf("FAIL image view absent\n");return 1;}
        const uint32_t texel=0x12340000u;
        img_upload(&image,VK_IMAGE_ASPECT_COLOR_BIT,0,0,&texel,VK_IMAGE_LAYOUT_GENERAL);
    }
    VkDescriptorSetLayoutBinding bindings[2]={{0,image_mode?VK_DESCRIPTOR_TYPE_STORAGE_IMAGE:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},{1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
    VkDescriptorSetLayoutCreateInfo dlci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.flags=db?VK_DESCRIPTOR_SET_LAYOUT_CREATE_DESCRIPTOR_BUFFER_BIT_EXT:0,.bindingCount=2,.pBindings=bindings};
    VkDescriptorSetLayout layout;VKC(vkCreateDescriptorSetLayout(dev,&dlci,NULL,&layout));
    VkPipelineLayoutCreateInfo lci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&layout};
    VkPipelineLayout pipeline_layout;VKC(vkCreatePipelineLayout(dev,&lci,NULL,&pipeline_layout));
    const char *shader_name=image_mode?(!strcmp(argv[4],"image1")?"descriptor-image1.comp":"descriptor-image64.comp"):"descriptor-buffer.comp";
    VkPipelineShaderStageCreateInfo stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader(shader_name),.pName="main"};
    VkComputePipelineCreateInfo pci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.flags=db?VK_PIPELINE_CREATE_DESCRIPTOR_BUFFER_BIT_EXT:0,.stage=stage,.layout=pipeline_layout};
    VkPipeline pipeline;VKC(create_compute(dev,VK_NULL_HANDLE,1,&pci,NULL,&pipeline));
    VkDescriptorSet set=VK_NULL_HANDLE;
    Buf heap={0};VkDeviceSize size=0,offsets[2]={0},slots[3]={0};
    if(db){
        layout_size(dev,layout,&size);binding_offset(dev,layout,0,&offsets[0]);binding_offset(dev,layout,1,&offsets[1]);
        VkDeviceSize align=descriptor_props.descriptorBufferOffsetAlignment;
        size_t desc_sizes[2]={image_mode?descriptor_props.storageImageDescriptorSize:descriptor_props.storageBufferDescriptorSize,descriptor_props.storageBufferDescriptorSize};
        if(!align || (align&(align-1)) || align>4096 || !size || size>HEAP || !desc_sizes[0] || !desc_sizes[1] || offsets[0]+desc_sizes[0]>size || offsets[1]+desc_sizes[1]>size || descriptor_props.maxResourceDescriptorBufferRange<HEAP){printf("FAIL invalid/unsupported descriptor properties\n");return 1;}
        heap=address_buffer(HEAP,VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT);
        VkDeviceSize stride=(size+align-1)&~(align-1);
        slots[1]=4096;slots[2]=(HEAP-stride)&~(align-1);
        for(unsigned s=0;s<3;s++)for(unsigned i=0;i<2;i++){
            VkDescriptorAddressInfoEXT ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_ADDRESS_INFO_EXT,.address=address_of(i?output:input)+G,.range=N*4,.format=VK_FORMAT_UNDEFINED};
            VkDescriptorGetInfoEXT gi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT,.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.data.pStorageBuffer=&ai};
            VkDescriptorImageInfo ii={.imageView=image.view,.imageLayout=VK_IMAGE_LAYOUT_GENERAL};
            if(image_mode && !i){gi.type=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;gi.data.pStorageImage=&ii;}
            get_descriptor(dev,&gi,desc_sizes[i],heap.map+slots[s]+offsets[i]);
        }
        if(opaque_heap)heap=import_heap(heap);
        printf("LAYOUT bytes=%llu alignment=%llu descriptor_sizes=%zu/%zu binding_offsets=%llu/%llu\n",(unsigned long long)size,(unsigned long long)align,desc_sizes[0],desc_sizes[1],(unsigned long long)offsets[0],(unsigned long long)offsets[1]);
    }else{
        VkDescriptorPoolSize ps[2]={{bindings[0].descriptorType,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1}};
        VkDescriptorPoolCreateInfo dpci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=2,.pPoolSizes=ps};
        VkDescriptorPool pool;VKC(vkCreateDescriptorPool(dev,&dpci,NULL,&pool));
        VkDescriptorSetAllocateInfo allocate={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&layout};
        VKC(vkAllocateDescriptorSets(dev,&allocate,&set));
        VkDescriptorBufferInfo infos[2]={{input.buf,G,N*4},{output.buf,G,N*4}};
        VkDescriptorImageInfo ii={.imageView=image.view,.imageLayout=VK_IMAGE_LAYOUT_GENERAL};
        VkWriteDescriptorSet writes[2];memset(writes,0,sizeof(writes));
        for(unsigned i=0;i<2;i++)writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=i,.descriptorCount=1,.descriptorType=bindings[i].descriptorType,.pBufferInfo=image_mode&&!i?NULL:&infos[i],.pImageInfo=image_mode&&!i?&ii:NULL};
        vkUpdateDescriptorSets(dev,2,writes,0,NULL);
    }
    unsigned failures=0,guards=0;
    for(unsigned iteration=0;iteration<(db?3u:1u);iteration++){
        memset(output.map,0xa5,(size_t)output.size);
        VkCommandBuffer cb=cb_begin();
        VkMemoryBarrier before={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
        vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&before,0,NULL,0,NULL);
        vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
        if(db){
            VkDescriptorBufferBindingInfoEXT bind={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_BUFFER_BINDING_INFO_EXT,.address=address_of(heap),.usage=VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT};
            uint32_t index=0;bind_buffers(cb,1,&bind);set_offsets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline_layout,0,1,&index,&slots[iteration]);
        }else vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline_layout,0,1,&set,0,NULL);
        dispatch(cb,image_mode&&!strcmp(argv[4],"image1")?N:1,1,1);
        VkMemoryBarrier after={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
        vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&after,0,NULL,0,NULL);
        printf("PHASE submit mode=%s offset=%llu\n",argv[3],(unsigned long long)slots[iteration]);cb_submit(cb);
        unsigned wrong=0;
        for(unsigned i=0;i<N;i++)if(odata[i]!=0x12340007u+i)wrong++;
        unsigned guard=check_guards(input,G,N*4)+check_guards(output,G,N*4);
        failures+=wrong;guards+=guard;
        printf("RESULT offset=%llu wrong=%u guard_violations=%u first=0x%x last=0x%x\n",(unsigned long long)slots[iteration],wrong,guard,odata[0],odata[N-1]);
    }
    printf("descriptor_buffer_probe=%s mode=%s shader=%s opaque_heap=%u wrong=%u guard_violations=%u gpu_tested=1\n",failures||guards?"FAIL":"PASS",argv[3],image_mode?argv[4]:"ssbo64",opaque_heap,failures,guards);
    return failures||guards?1:0;
}
