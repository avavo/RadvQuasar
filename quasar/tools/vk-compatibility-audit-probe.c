/* SPDX-License-Identifier: MIT. Record capability facts needed by DXVK/vkd3d; no game-support guarantee. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

int main(int argc,char **argv)
{
   if(argc!=3)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   probe_api_version=VK_API_VERSION_1_3;init_vulkan(argv[1]);
   PFN_vkGetPhysicalDeviceFeatures2 features2=(PFN_vkGetPhysicalDeviceFeatures2)gipa(inst,"vkGetPhysicalDeviceFeatures2");
   PFN_vkGetPhysicalDeviceProperties2 properties2=(PFN_vkGetPhysicalDeviceProperties2)gipa(inst,"vkGetPhysicalDeviceProperties2");
   PFN_vkEnumerateDeviceExtensionProperties extensions=(PFN_vkEnumerateDeviceExtensionProperties)gipa(inst,"vkEnumerateDeviceExtensionProperties");
   if(!features2||!properties2||!extensions)return 2;
   uint32_t count=0;VKC(extensions(phys,NULL,&count,NULL));VkExtensionProperties *list=calloc(count,sizeof(*list));
   if(!list)return 2;VKC(extensions(phys,NULL,&count,list));
   const char *wanted[]={"VK_EXT_mesh_shader","VK_EXT_fragment_shader_interlock","VK_EXT_robustness2",
      "VK_KHR_push_descriptor","VK_KHR_shared_presentable_image","VK_KHR_ray_tracing_pipeline",
      "VK_KHR_acceleration_structure","VK_KHR_ray_query","VK_EXT_extended_dynamic_state3"};bool found[ARRAY_LEN(wanted)]={0};
   for(unsigned j=0;j<ARRAY_LEN(wanted);++j){for(unsigned i=0;i<count;++i)if(!strcmp(wanted[j],list[i].extensionName))found[j]=true;
      printf("compat_extension=%s advertised=%u\n",wanted[j],found[j]);}
   free(list);
   VkPhysicalDeviceVulkan12Features f12={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
   VkPhysicalDeviceVulkan11Features f11={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,.pNext=&f12};
   VkPhysicalDeviceMeshShaderFeaturesEXT mesh={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT};
   VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT interlock={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT};
   VkPhysicalDeviceExtendedDynamicState3FeaturesEXT eds3={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_3_FEATURES_EXT};
   if(found[0]){mesh.pNext=f12.pNext;f12.pNext=&mesh;}
   if(found[1]){interlock.pNext=f12.pNext;f12.pNext=&interlock;}
   if(found[8]){eds3.pNext=f12.pNext;f12.pNext=&eds3;}
   VkPhysicalDeviceFeatures2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&f11};features2(phys,&f);
   printf("compat_core precise_occlusion=%u shader_int64=%u sparse_binding=%u sparse_image2d=%u\n",
      f.features.occlusionQueryPrecise,f.features.shaderInt64,f.features.sparseBinding,f.features.sparseResidencyImage2D);
   printf("compat_dx12 shader_draw_parameters=%u mirror_clamp=%u descriptor_indexing=%u runtime_array=%u variable_count=%u partially_bound=%u\n",
      f11.shaderDrawParameters,f12.samplerMirrorClampToEdge,f12.descriptorIndexing,f12.runtimeDescriptorArray,
      f12.descriptorBindingVariableDescriptorCount,f12.descriptorBindingPartiallyBound);
   printf("compat_dx12 sampled_update_after_bind=%u storage_buffer_update_after_bind=%u storage_image_update_after_bind=%u storage_texel_update_after_bind=%u uniform_texel_update_after_bind=%u\n",
      f12.descriptorBindingSampledImageUpdateAfterBind,f12.descriptorBindingStorageBufferUpdateAfterBind,
      f12.descriptorBindingStorageImageUpdateAfterBind,f12.descriptorBindingStorageTexelBufferUpdateAfterBind,
      f12.descriptorBindingUniformTexelBufferUpdateAfterBind);
   printf("compat_mesh mesh=%u task=%u interlock_pixel=%u interlock_sample=%u\n",mesh.meshShader,mesh.taskShader,
      interlock.fragmentShaderPixelInterlock,interlock.fragmentShaderSampleInterlock);
   printf("compat_optional rasterization_stream=%u extra_primitive_overestimation=%u\n",
      eds3.extendedDynamicState3RasterizationStream,eds3.extendedDynamicState3ExtraPrimitiveOverestimationSize);
   VkPhysicalDeviceSamplerFilterMinmaxProperties minmax={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SAMPLER_FILTER_MINMAX_PROPERTIES};
   VkPhysicalDeviceSubgroupProperties subgroup={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,.pNext=&minmax};
   VkPhysicalDeviceDescriptorIndexingProperties limits={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_PROPERTIES,.pNext=&subgroup};
   VkPhysicalDeviceProperties2 p={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&limits};properties2(phys,&p);
   printf("compat_descriptor_limits sampled=%u storage_buffer=%u storage_image=%u all_pools=%u samplers=%u\n",
      limits.maxDescriptorSetUpdateAfterBindSampledImages,limits.maxDescriptorSetUpdateAfterBindStorageBuffers,
      limits.maxDescriptorSetUpdateAfterBindStorageImages,limits.maxUpdateAfterBindDescriptorsInAllPools,
      limits.maxDescriptorSetUpdateAfterBindSamplers);
   printf("compat_subgroups size=%u stages=0x%x operations=0x%x minmax_single_component=%u\n",
      subgroup.subgroupSize,subgroup.supportedStages,subgroup.supportedOperations,minmax.filterMinmaxSingleComponentFormats);
   const VkFormat formats[]={VK_FORMAT_R8_UNORM,VK_FORMAT_R16_UNORM,VK_FORMAT_R32_SFLOAT,
      VK_FORMAT_R32_UINT,VK_FORMAT_R32_SINT,VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_R16G16B16A16_SFLOAT,
      VK_FORMAT_R32G32B32A32_SFLOAT,VK_FORMAT_D24_UNORM_S8_UINT,VK_FORMAT_D32_SFLOAT_S8_UINT};
   for(unsigned i=0;i<ARRAY_LEN(formats);++i){VkFormatProperties fp;vkGetPhysicalDeviceFormatProperties(phys,formats[i],&fp);
      printf("compat_format=%u optimal=0x%x linear=0x%x buffer=0x%x\n",formats[i],fp.optimalTilingFeatures,fp.linearTilingFeatures,fp.bufferFeatures);}
   uint32_t nq=0;vkGetPhysicalDeviceQueueFamilyProperties(phys,&nq,NULL);VkQueueFamilyProperties *qs=calloc(nq,sizeof(*qs));
   if(!qs)return 2;vkGetPhysicalDeviceQueueFamilyProperties(phys,&nq,qs);
   for(unsigned i=0;i<nq;++i)printf("compat_queue=%u flags=0x%x count=%u\n",i,qs[i].queueFlags,qs[i].queueCount);
   free(qs);printf("compatibility_audit=COLLECTED execution_validation=0 game_validation=0\n");return 0;
}
