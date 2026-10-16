/* SPDX-License-Identifier: MIT */
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
   if (argc < 2) return 2;
   const char *path = !strncmp(argv[1], "loader:", 7) ? argv[1] + 7 : argv[1];
   void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
   if (!library) { fprintf(stderr, "%s\n", dlerror()); return 2; }
   PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)dlsym(library, "vkGetInstanceProcAddr");
   if (!get) return 2;
   PFN_vkEnumerateInstanceExtensionProperties enumerate = (PFN_vkEnumerateInstanceExtensionProperties)get(0, "vkEnumerateInstanceExtensionProperties");
   PFN_vkCreateInstance create = (PFN_vkCreateInstance)get(0, "vkCreateInstance");
   uint32_t count = 0;
   if (!enumerate || !create || enumerate(NULL, &count, NULL)) return 2;
   VkExtensionProperties *properties = calloc(count, sizeof(*properties));
   if (!properties || enumerate(NULL, &count, properties)) return 2;
   const char *surface[] = {NULL, "VK_KHR_xlib_surface", "VK_KHR_android_surface", "VK_EXT_headless_surface"};
   int errors = 0;
   for (unsigned variant = 0; variant < 4; ++variant) {
      const char *extensions[4] = {"VK_KHR_surface", "VK_KHR_get_surface_capabilities2", "VK_EXT_surface_maintenance1", surface[variant]};
      unsigned requested = variant ? 4 : 3;
      int advertised = 1;
      for (unsigned i = 0; i < requested; ++i) {
         int found = 0;
         for (unsigned j = 0; j < count; ++j)
            found |= !strcmp(extensions[i], properties[j].extensionName);
         advertised &= found;
      }
      VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_3};
      VkInstanceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app,
                                   .enabledExtensionCount = requested, .ppEnabledExtensionNames = extensions};
      VkInstance instance = VK_NULL_HANDLE;
      VkResult result = create(&info, NULL, &instance);
      printf("instance_extensions surface=%s advertised=%d result=%d\n", surface[variant] ? surface[variant] : "none", advertised, result);
      if (result == VK_SUCCESS) {
         PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)get(instance, "vkDestroyInstance");
         destroy(instance, NULL);
      }
      errors += advertised && result != VK_SUCCESS;
   }
   free(properties);
   dlclose(library);
   return errors != 0;
}
