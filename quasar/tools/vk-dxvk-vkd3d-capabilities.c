/* SPDX-License-Identifier: MIT */
/*
 * Read-only Android Vulkan capability probe for DXVK 3.x and VKD3D-Proton 3.2.
 *
 * Usage:
 *   vk-dxvk-vkd3d-capabilities system
 *   QUASAR_BCN=1 vk-dxvk-vkd3d-capabilities hal /path/to/vulkan.quasar.so
 *
 * The HAL mode opens the AdrenoTools library directly, which lets us inspect
 * Quasar without changing the Vulkan driver selected by the Android system.
 */
#define _GNU_SOURCE

#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vulkan/vulkan.h>

struct hw_module;
struct hw_device;
struct hw_module_methods {
   int (*open)(const struct hw_module *, const char *, struct hw_device **);
};
struct hw_module {
   uint32_t tag;
   uint16_t version, hal_version;
   const char *id, *name, *author;
   struct hw_module_methods *methods;
   void *dso;
   uint64_t reserved[25];
};
struct hw_device {
   uint32_t tag, version;
   struct hw_module *module;
   int (*close)(struct hw_device *);
   uint64_t reserved[12];
};
struct hwvulkan_device {
   struct hw_device common;
   PFN_vkEnumerateInstanceExtensionProperties enumerate_instance_extensions;
   PFN_vkCreateInstance create_instance;
   PFN_vkGetInstanceProcAddr get_instance_proc_addr;
};

#define LOAD_PROC(dst, gipa, instance, name) \
   do { \
      (dst) = (void *)(gipa)((instance), #name); \
      if (!(dst)) { \
         fprintf(stderr, "missing_instance_proc=%s\n", #name); \
         goto cleanup; \
      } \
   } while (0)

static bool
has_extension(const VkExtensionProperties *extensions, uint32_t count, const char *name)
{
   for (uint32_t i = 0; i < count; ++i) {
      if (strcmp(extensions[i].extensionName, name) == 0)
         return true;
   }
   return false;
}

static bool
print_extension(const VkExtensionProperties *extensions, uint32_t count, const char *name)
{
   const bool supported = has_extension(extensions, count, name);
   printf("extension.%s=%s\n", name, supported ? "yes" : "no");
   return supported;
}

static bool
all_descriptor_indexing_features(const VkPhysicalDeviceVulkan12Features *f)
{
   return f->descriptorIndexing &&
          f->shaderInputAttachmentArrayDynamicIndexing &&
          f->shaderUniformTexelBufferArrayDynamicIndexing &&
          f->shaderStorageTexelBufferArrayDynamicIndexing &&
          f->shaderUniformBufferArrayNonUniformIndexing &&
          f->shaderSampledImageArrayNonUniformIndexing &&
          f->shaderStorageBufferArrayNonUniformIndexing &&
          f->shaderStorageImageArrayNonUniformIndexing &&
          f->shaderInputAttachmentArrayNonUniformIndexing &&
          f->shaderUniformTexelBufferArrayNonUniformIndexing &&
          f->shaderStorageTexelBufferArrayNonUniformIndexing &&
          f->descriptorBindingUniformBufferUpdateAfterBind &&
          f->descriptorBindingSampledImageUpdateAfterBind &&
          f->descriptorBindingStorageImageUpdateAfterBind &&
          f->descriptorBindingStorageBufferUpdateAfterBind &&
          f->descriptorBindingUniformTexelBufferUpdateAfterBind &&
          f->descriptorBindingStorageTexelBufferUpdateAfterBind &&
          f->descriptorBindingUpdateUnusedWhilePending &&
          f->descriptorBindingPartiallyBound &&
          f->descriptorBindingVariableDescriptorCount &&
          f->runtimeDescriptorArray;
}

int
main(int argc, char **argv)
{
   void *library = NULL;
   struct hwvulkan_device *hal_device = NULL;
   PFN_vkGetInstanceProcAddr gipa = NULL;
   VkInstance instance = VK_NULL_HANDLE;
   bool opened_hal = false;
   bool overall_pass = true;
   int result = 2;

   if (argc == 2 && strcmp(argv[1], "system") == 0) {
      library = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
      if (!library) {
         fprintf(stderr, "dlopen_system_vulkan=%s\n", dlerror());
         goto cleanup;
      }
      gipa = (PFN_vkGetInstanceProcAddr)dlsym(library, "vkGetInstanceProcAddr");
   } else if (argc == 3 && strcmp(argv[1], "hal") == 0) {
      library = dlopen(argv[2], RTLD_NOW | RTLD_LOCAL);
      if (!library) {
         fprintf(stderr, "dlopen_hal=%s\n", dlerror());
         goto cleanup;
      }
      struct hw_module *module = (struct hw_module *)dlsym(library, "HMI");
      if (!module || !module->methods || !module->methods->open) {
         fprintf(stderr, "invalid_android_vulkan_hal=HMI\n");
         goto cleanup;
      }
      struct hw_device *base_device = NULL;
      const int open_result = module->methods->open(module, "vk0", &base_device);
      if (open_result || !base_device) {
         fprintf(stderr, "hal_open_result=%d\n", open_result);
         goto cleanup;
      }
      hal_device = (struct hwvulkan_device *)base_device;
      gipa = hal_device->get_instance_proc_addr;
      fprintf(stderr, "hal_callbacks enumerate=%p create=%p gipa=%p\n",
              (void *)hal_device->enumerate_instance_extensions,
              (void *)hal_device->create_instance, (void *)gipa);
      opened_hal = true;
   } else {
      fprintf(stderr, "usage=vk-dxvk-vkd3d-capabilities system | hal <AdrenoTools-library>\n");
      goto cleanup;
   }
   if (!gipa) {
      fprintf(stderr, "vkGetInstanceProcAddr missing\n");
      goto cleanup;
   }

   PFN_vkEnumerateInstanceVersion enumerate_instance_version =
      (PFN_vkEnumerateInstanceVersion)gipa(VK_NULL_HANDLE, "vkEnumerateInstanceVersion");
   uint32_t loader_api_version = VK_API_VERSION_1_0;
   if (enumerate_instance_version)
      enumerate_instance_version(&loader_api_version);

   PFN_vkCreateInstance create_instance = NULL;
   PFN_vkEnumerateInstanceExtensionProperties enumerate_instance_extensions;
   if (gipa)
      create_instance = (PFN_vkCreateInstance)gipa(VK_NULL_HANDLE, "vkCreateInstance");
   if (!create_instance && hal_device)
      create_instance = hal_device->create_instance;
   if (!create_instance) {
      fprintf(stderr, "missing_instance_proc=vkCreateInstance\n");
      goto cleanup;
   }
   enumerate_instance_extensions = gipa ?
      (PFN_vkEnumerateInstanceExtensionProperties)gipa(
         VK_NULL_HANDLE, "vkEnumerateInstanceExtensionProperties") : NULL;
   if (!enumerate_instance_extensions && hal_device)
      enumerate_instance_extensions = hal_device->enumerate_instance_extensions;
   if (!enumerate_instance_extensions) {
      fprintf(stderr, "missing_instance_proc=vkEnumerateInstanceExtensionProperties\n");
      goto cleanup;
   }

   const VkApplicationInfo application = {
      .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
      .pApplicationName = "Quasar DXVK/VKD3D capability probe",
      .applicationVersion = 1,
      .pEngineName = "Quasar",
      .engineVersion = 1,
      .apiVersion = loader_api_version < VK_API_VERSION_1_4 ?
                    loader_api_version : VK_API_VERSION_1_4,
   };
   const VkInstanceCreateInfo instance_info = {
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &application,
   };
   VkResult vk_result = create_instance(&instance_info, NULL, &instance);
   if (vk_result != VK_SUCCESS) {
      fprintf(stderr, "vkCreateInstance=%d requested_api=%u.%u\n", vk_result,
              VK_API_VERSION_MAJOR(application.apiVersion),
              VK_API_VERSION_MINOR(application.apiVersion));
      goto cleanup;
   }

   PFN_vkEnumeratePhysicalDevices enumerate_physical_devices;
   PFN_vkGetPhysicalDeviceQueueFamilyProperties get_queue_family_properties;
   PFN_vkGetPhysicalDeviceProperties2 get_properties2;
   PFN_vkGetPhysicalDeviceFeatures2 get_features2;
   PFN_vkEnumerateDeviceExtensionProperties enumerate_device_extensions;
   PFN_vkDestroyInstance destroy_instance;
   LOAD_PROC(enumerate_physical_devices, gipa, instance, vkEnumeratePhysicalDevices);
   LOAD_PROC(get_queue_family_properties, gipa, instance, vkGetPhysicalDeviceQueueFamilyProperties);
   LOAD_PROC(get_properties2, gipa, instance, vkGetPhysicalDeviceProperties2);
   LOAD_PROC(get_features2, gipa, instance, vkGetPhysicalDeviceFeatures2);
   LOAD_PROC(enumerate_device_extensions, gipa, instance, vkEnumerateDeviceExtensionProperties);
   LOAD_PROC(destroy_instance, gipa, instance, vkDestroyInstance);

   uint32_t physical_device_count = 0;
   vk_result = enumerate_physical_devices(instance, &physical_device_count, NULL);
   if (vk_result != VK_SUCCESS || !physical_device_count) {
      fprintf(stderr, "physical_device_count=%u enumerate_result=%d\n",
              physical_device_count, vk_result);
      goto cleanup;
   }
   VkPhysicalDevice *physical_devices = calloc(physical_device_count, sizeof(*physical_devices));
   if (!physical_devices)
      goto cleanup;
   vk_result = enumerate_physical_devices(instance, &physical_device_count, physical_devices);
   if (vk_result != VK_SUCCESS) {
      free(physical_devices);
      fprintf(stderr, "enumerate_physical_devices=%d\n", vk_result);
      goto cleanup;
   }

   printf("loader_api_version=%u.%u.%u\n", VK_API_VERSION_MAJOR(loader_api_version),
          VK_API_VERSION_MINOR(loader_api_version), VK_API_VERSION_PATCH(loader_api_version));
   printf("physical_device_count=%u\n", physical_device_count);
   for (uint32_t d = 0; d < physical_device_count; ++d) {
      VkPhysicalDeviceVulkan11Properties p11 = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES,
      };
      VkPhysicalDeviceDescriptorIndexingProperties indexing_properties = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_PROPERTIES,
      };
      VkPhysicalDeviceVulkan12Properties p12 = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES,
         .pNext = &indexing_properties,
      };
      indexing_properties.pNext = &p11;
      VkPhysicalDeviceProperties2 properties = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
         .pNext = &p12,
      };
      get_properties2(physical_devices[d], &properties);

      uint32_t extension_count = 0;
      vk_result = enumerate_device_extensions(physical_devices[d], NULL, &extension_count, NULL);
      if (vk_result != VK_SUCCESS) {
         fprintf(stderr, "enumerate_extensions=%d device=%u\n", vk_result, d);
         continue;
      }
      VkExtensionProperties *extensions = calloc(extension_count, sizeof(*extensions));
      if (!extensions) {
         free(physical_devices);
         goto cleanup;
      }
      vk_result = enumerate_device_extensions(physical_devices[d], NULL, &extension_count, extensions);
      if (vk_result != VK_SUCCESS) {
         fprintf(stderr, "enumerate_extensions=%d device=%u\n", vk_result, d);
         free(extensions);
         continue;
      }

      const bool has_descriptor_heap_extension = has_extension(
         extensions, extension_count, VK_EXT_DESCRIPTOR_HEAP_EXTENSION_NAME);
      if (has_descriptor_heap_extension) {
         VkPhysicalDeviceDescriptorHeapPropertiesEXT descriptor_heap_properties = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_HEAP_PROPERTIES_EXT,
         };
         VkPhysicalDeviceProperties2 descriptor_heap_properties2 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
            .pNext = &descriptor_heap_properties,
         };
         get_properties2(physical_devices[d], &descriptor_heap_properties2);
         printf("device.%u.descriptor_heap.max_resource_heap_size=%llu\n", d,
                (unsigned long long)descriptor_heap_properties.maxResourceHeapSize);
         printf("device.%u.descriptor_heap.min_resource_reserved=%llu\n", d,
                (unsigned long long)descriptor_heap_properties.minResourceHeapReservedRange);
         printf("device.%u.descriptor_heap.max_sampler_heap_size=%llu\n", d,
                (unsigned long long)descriptor_heap_properties.maxSamplerHeapSize);
         printf("device.%u.descriptor_heap.min_sampler_reserved_embedded=%llu\n", d,
                (unsigned long long)descriptor_heap_properties.minSamplerHeapReservedRangeWithEmbedded);
         printf("device.%u.descriptor_heap.descriptor_sizes=sampler:%llu,image:%llu,buffer:%llu\n", d,
                (unsigned long long)descriptor_heap_properties.samplerDescriptorSize,
                (unsigned long long)descriptor_heap_properties.imageDescriptorSize,
                (unsigned long long)descriptor_heap_properties.bufferDescriptorSize);
      }

      VkPhysicalDeviceRobustness2FeaturesEXT robustness2 = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT,
      };
      VkPhysicalDeviceMaintenance6FeaturesKHR maintenance6 = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_6_FEATURES_KHR,
         .pNext = &robustness2,
      };
      VkPhysicalDeviceMaintenance5FeaturesKHR maintenance5 = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES_KHR,
         .pNext = &maintenance6,
      };
      VkPhysicalDeviceTransformFeedbackFeaturesEXT transform_feedback = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT,
         .pNext = &maintenance5,
      };
      VkPhysicalDeviceDepthClipEnableFeaturesEXT depth_clip = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_ENABLE_FEATURES_EXT,
         .pNext = &transform_feedback,
      };
      VkPhysicalDeviceVulkan12Features f12 = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
         .pNext = &depth_clip,
      };
      VkPhysicalDeviceVulkan13Features f13 = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
         .pNext = &f12,
      };
      VkPhysicalDeviceVulkan11Features f11 = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
         .pNext = &f13,
      };
      VkPhysicalDeviceDescriptorHeapFeaturesEXT descriptor_heap = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_HEAP_FEATURES_EXT,
      };
      if (has_descriptor_heap_extension)
         robustness2.pNext = &descriptor_heap;
      VkPhysicalDeviceFeatures2 features = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
         .pNext = &f11,
      };
      get_features2(physical_devices[d], &features);

      uint32_t queue_family_count = 0;
      get_queue_family_properties(physical_devices[d], &queue_family_count, NULL);
      VkQueueFamilyProperties *queue_families = calloc(queue_family_count, sizeof(*queue_families));
      if (!queue_families) {
         free(extensions);
         free(physical_devices);
         goto cleanup;
      }
      get_queue_family_properties(physical_devices[d], &queue_family_count, queue_families);
      bool graphics_queue = false;
      for (uint32_t q = 0; q < queue_family_count; ++q)
         graphics_queue |= queue_families[q].queueCount > 0 &&
                           (queue_families[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;
      free(queue_families);
      printf("device.%u.graphics_queue=%s\n", d, graphics_queue ? "yes" : "no");

      bool dxvk_features = true;
#define CHECK_DXVK_FEATURE(name, value) do { \
   const bool supported = !!(value); \
   printf("device.%u.dxvk_feature.%s=%s\n", d, name, supported ? "yes" : "no"); \
   dxvk_features = dxvk_features && supported; \
} while (0)
      CHECK_DXVK_FEATURE("depthBiasClamp", features.features.depthBiasClamp);
      CHECK_DXVK_FEATURE("depthClamp", features.features.depthClamp);
      CHECK_DXVK_FEATURE("dualSrcBlend", features.features.dualSrcBlend);
      CHECK_DXVK_FEATURE("fillModeNonSolid", features.features.fillModeNonSolid);
      CHECK_DXVK_FEATURE("fragmentStoresAndAtomics", features.features.fragmentStoresAndAtomics);
      CHECK_DXVK_FEATURE("fullDrawIndexUint32", features.features.fullDrawIndexUint32);
      CHECK_DXVK_FEATURE("geometryShader", features.features.geometryShader);
      CHECK_DXVK_FEATURE("imageCubeArray", features.features.imageCubeArray);
      CHECK_DXVK_FEATURE("independentBlend", features.features.independentBlend);
      CHECK_DXVK_FEATURE("multiDrawIndirect", features.features.multiDrawIndirect);
      CHECK_DXVK_FEATURE("multiViewport", features.features.multiViewport);
      CHECK_DXVK_FEATURE("occlusionQueryPrecise", features.features.occlusionQueryPrecise);
      CHECK_DXVK_FEATURE("robustBufferAccess", features.features.robustBufferAccess);
      CHECK_DXVK_FEATURE("sampleRateShading", features.features.sampleRateShading);
      CHECK_DXVK_FEATURE("samplerAnisotropy", features.features.samplerAnisotropy);
      CHECK_DXVK_FEATURE("shaderClipDistance", features.features.shaderClipDistance);
      CHECK_DXVK_FEATURE("shaderCullDistance", features.features.shaderCullDistance);
      CHECK_DXVK_FEATURE("shaderImageGatherExtended", features.features.shaderImageGatherExtended);
      CHECK_DXVK_FEATURE("shaderInt16", features.features.shaderInt16);
      CHECK_DXVK_FEATURE("shaderInt64", features.features.shaderInt64);
      CHECK_DXVK_FEATURE("shaderSampledImageArrayDynamicIndexing",
                         features.features.shaderSampledImageArrayDynamicIndexing);
      CHECK_DXVK_FEATURE("textureCompressionBC", features.features.textureCompressionBC);
      CHECK_DXVK_FEATURE("shaderDrawParameters", f11.shaderDrawParameters);
      CHECK_DXVK_FEATURE("storageBuffer16BitAccess", f11.storageBuffer16BitAccess);
      CHECK_DXVK_FEATURE("bufferDeviceAddress", f12.bufferDeviceAddress);
      CHECK_DXVK_FEATURE("descriptorIndexing", f12.descriptorIndexing);
      CHECK_DXVK_FEATURE("storageBuffer8BitAccess", f12.storageBuffer8BitAccess);
      CHECK_DXVK_FEATURE("descriptorBindingSampledImageUpdateAfterBind",
                         f12.descriptorBindingSampledImageUpdateAfterBind);
      CHECK_DXVK_FEATURE("descriptorBindingUpdateUnusedWhilePending",
                         f12.descriptorBindingUpdateUnusedWhilePending);
      CHECK_DXVK_FEATURE("descriptorBindingPartiallyBound", f12.descriptorBindingPartiallyBound);
      CHECK_DXVK_FEATURE("runtimeDescriptorArray", f12.runtimeDescriptorArray);
      CHECK_DXVK_FEATURE("samplerMirrorClampToEdge", f12.samplerMirrorClampToEdge);
      CHECK_DXVK_FEATURE("scalarBlockLayout", f12.scalarBlockLayout);
      CHECK_DXVK_FEATURE("shaderInt8", f12.shaderInt8);
      CHECK_DXVK_FEATURE("timelineSemaphore", f12.timelineSemaphore);
      CHECK_DXVK_FEATURE("uniformBufferStandardLayout", f12.uniformBufferStandardLayout);
      CHECK_DXVK_FEATURE("vulkanMemoryModel", f12.vulkanMemoryModel);
      CHECK_DXVK_FEATURE("inlineUniformBlock", f13.inlineUniformBlock);
      CHECK_DXVK_FEATURE("computeFullSubgroups", f13.computeFullSubgroups);
      CHECK_DXVK_FEATURE("dynamicRendering", f13.dynamicRendering);
      CHECK_DXVK_FEATURE("maintenance4", f13.maintenance4);
      CHECK_DXVK_FEATURE("shaderDemoteToHelperInvocation", f13.shaderDemoteToHelperInvocation);
      CHECK_DXVK_FEATURE("shaderZeroInitializeWorkgroupMemory", f13.shaderZeroInitializeWorkgroupMemory);
      CHECK_DXVK_FEATURE("subgroupSizeControl", f13.subgroupSizeControl);
      CHECK_DXVK_FEATURE("synchronization2", f13.synchronization2);
      CHECK_DXVK_FEATURE("depthClipEnable", depth_clip.depthClipEnable);
      CHECK_DXVK_FEATURE("robustBufferAccess2", robustness2.robustBufferAccess2);
      CHECK_DXVK_FEATURE("nullDescriptor", robustness2.nullDescriptor);
#undef CHECK_DXVK_FEATURE

      bool vkd3d_indexing_features = all_descriptor_indexing_features(&f12);
      const bool vkd3d_robustness_features = robustness2.robustBufferAccess2 &&
         robustness2.robustImageAccess2 && robustness2.nullDescriptor;

      printf("device.%u.name=%s\n", d, properties.properties.deviceName);
      printf("device.%u.api_version=%u.%u.%u\n", d,
             VK_API_VERSION_MAJOR(properties.properties.apiVersion),
             VK_API_VERSION_MINOR(properties.properties.apiVersion),
             VK_API_VERSION_PATCH(properties.properties.apiVersion));
      printf("device.%u.driver_version=%u\n", d, properties.properties.driverVersion);
      printf("device.%u.max_push_constants=%u\n", d, properties.properties.limits.maxPushConstantsSize);
      printf("device.%u.dxvk_descriptor_heap_feature=%s\n", d,
             descriptor_heap.descriptorHeap ? "yes" : "no");
      const bool has_descriptor_buffer_extension = has_extension(
         extensions, extension_count, VK_EXT_DESCRIPTOR_BUFFER_EXTENSION_NAME);
      if (has_descriptor_buffer_extension) {
         VkPhysicalDeviceDescriptorBufferFeaturesEXT descriptor_buffer = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT,
         };
         VkPhysicalDeviceFeatures2 descriptor_buffer_features = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &descriptor_buffer,
         };
         get_features2(physical_devices[d], &descriptor_buffer_features);
         printf("device.%u.descriptor_buffer_feature=%s\n", d,
                descriptor_buffer.descriptorBuffer ? "yes" : "no");
      }
      const bool has_mutable_descriptor_extension = has_extension(
         extensions, extension_count, VK_EXT_MUTABLE_DESCRIPTOR_TYPE_EXTENSION_NAME);
      if (has_mutable_descriptor_extension) {
         VkPhysicalDeviceMutableDescriptorTypeFeaturesEXT mutable_descriptor = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MUTABLE_DESCRIPTOR_TYPE_FEATURES_EXT,
         };
         VkPhysicalDeviceFeatures2 mutable_descriptor_features = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &mutable_descriptor,
         };
         get_features2(physical_devices[d], &mutable_descriptor_features);
         printf("device.%u.mutable_descriptor_type_feature=%s\n", d,
                mutable_descriptor.mutableDescriptorType ? "yes" : "no");
      }
      printf("device.%u.vkd3d_descriptor_indexing_features=%s\n", d,
             vkd3d_indexing_features ? "PASS" : "FAIL");
      printf("device.%u.max_update_after_bind_all_pools=%u\n", d,
             indexing_properties.maxUpdateAfterBindDescriptorsInAllPools);
      printf("device.%u.max_update_after_bind_samplers=%u\n", d,
             indexing_properties.maxDescriptorSetUpdateAfterBindSamplers);
      printf("device.%u.max_update_after_bind_sampled_images=%u\n", d,
             indexing_properties.maxDescriptorSetUpdateAfterBindSampledImages);
      printf("device.%u.max_update_after_bind_storage_images=%u\n", d,
             indexing_properties.maxDescriptorSetUpdateAfterBindStorageImages);
      printf("device.%u.max_update_after_bind_storage_buffers=%u\n", d,
             indexing_properties.maxDescriptorSetUpdateAfterBindStorageBuffers);
      printf("device.%u.max_update_after_bind_input_attachments=%u\n", d,
             indexing_properties.maxDescriptorSetUpdateAfterBindInputAttachments);

      bool dxvk_extensions = true;
      dxvk_extensions = print_extension(extensions, extension_count,
                                        VK_EXT_DEPTH_CLIP_ENABLE_EXTENSION_NAME) && dxvk_extensions;
      dxvk_extensions = print_extension(extensions, extension_count,
                                        VK_KHR_MAINTENANCE_5_EXTENSION_NAME) && dxvk_extensions;
      dxvk_extensions = print_extension(extensions, extension_count,
                                        VK_KHR_MAINTENANCE_6_EXTENSION_NAME) && dxvk_extensions;
      dxvk_extensions = print_extension(extensions, extension_count,
                                        VK_KHR_LOAD_STORE_OP_NONE_EXTENSION_NAME) && dxvk_extensions;
      const bool robustness2_extension = print_extension(extensions, extension_count,
                                                          VK_EXT_ROBUSTNESS_2_EXTENSION_NAME);
      dxvk_extensions = robustness2_extension && dxvk_extensions;
      dxvk_extensions = print_extension(extensions, extension_count,
                                        VK_EXT_TRANSFORM_FEEDBACK_EXTENSION_NAME) && dxvk_extensions;
      const bool push_descriptor_extension = print_extension(
         extensions, extension_count, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME);
      const bool vkd3d_extensions = robustness2_extension && push_descriptor_extension;
      const bool vkd3d_maintenance5_extension = print_extension(
         extensions, extension_count, VK_KHR_MAINTENANCE_5_EXTENSION_NAME);
      const bool vkd3d_maintenance6_extension = print_extension(
         extensions, extension_count, VK_KHR_MAINTENANCE_6_EXTENSION_NAME);
      const bool vkd3d_maintenance_extensions = vkd3d_maintenance5_extension &&
         vkd3d_maintenance6_extension;
      printf("device.%u.vkd3d_maintenance5_feature=%s\n", d, maintenance5.maintenance5 ? "yes" : "no");
      printf("device.%u.vkd3d_maintenance6_feature=%s\n", d, maintenance6.maintenance6 ? "yes" : "no");
      printf("device.%u.vkd3d_robust_image_access2=%s\n", d,
             robustness2.robustImageAccess2 ? "yes" : "no");
      print_extension(extensions, extension_count, VK_EXT_IMAGE_VIEW_MIN_LOD_EXTENSION_NAME);
      print_extension(extensions, extension_count, VK_EXT_DESCRIPTOR_BUFFER_EXTENSION_NAME);
      print_extension(extensions, extension_count, VK_EXT_MUTABLE_DESCRIPTOR_TYPE_EXTENSION_NAME);
      print_extension(extensions, extension_count, VK_EXT_DESCRIPTOR_HEAP_EXTENSION_NAME);

      const bool vkd3d_limits =
         indexing_properties.maxDescriptorSetUpdateAfterBindSamplers >= 1000000 &&
         indexing_properties.maxDescriptorSetUpdateAfterBindSampledImages >= 1000000 &&
         indexing_properties.maxDescriptorSetUpdateAfterBindStorageImages >= 1000000 &&
         indexing_properties.maxDescriptorSetUpdateAfterBindStorageBuffers >= 1000000 &&
         indexing_properties.maxDescriptorSetUpdateAfterBindInputAttachments >= 1000000;
      const bool vkd3d_features =
         f12.samplerMirrorClampToEdge && f11.shaderDrawParameters &&
         vkd3d_indexing_features && vkd3d_robustness_features &&
         maintenance5.maintenance5 && maintenance6.maintenance6;

      const bool dxvk_pass = properties.properties.apiVersion >= VK_API_VERSION_1_3 &&
             graphics_queue && dxvk_extensions && dxvk_features &&
             (properties.properties.limits.maxPushConstantsSize >= 256 ||
              (has_descriptor_heap_extension && descriptor_heap.descriptorHeap));
      const bool vkd3d_pass = properties.properties.apiVersion >= VK_API_VERSION_1_3 &&
             graphics_queue && vkd3d_extensions && vkd3d_maintenance_extensions &&
             vkd3d_limits && vkd3d_features;
      printf("device.%u.dxvk_3x_minimum=%s\n", d, dxvk_pass ? "PASS" : "FAIL");
      printf("device.%u.vkd3d_3_2_minimum=%s\n", d, vkd3d_pass ? "PASS" : "FAIL");
      overall_pass = overall_pass && dxvk_pass && vkd3d_pass;
      free(extensions);
   }
   free(physical_devices);
   result = overall_pass ? 0 : 1;

cleanup:
   if (instance) {
      PFN_vkDestroyInstance destroy_instance =
         (PFN_vkDestroyInstance)gipa(instance, "vkDestroyInstance");
      if (destroy_instance)
         destroy_instance(instance, NULL);
   }
   if (opened_hal && hal_device && hal_device->common.close)
      hal_device->common.close(&hal_device->common);
   if (library)
      dlclose(library);
   return result;
}
