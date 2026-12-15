/*
 * Copyright © 2016 Red Hat
 * based on intel anv code:
 * Copyright © 2015 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "radv_wsi.h"
#include "radv_buffer.h"
#include "radv_buffer_view.h"
#include "radv_device.h"
#include "radv_device_memory.h"
#include "radv_entrypoints.h"
#include "radv_physical_device.h"
#include "radv_queue.h"
#include "radv_shader.h"

#include "tools/radv_debug.h"
#include "wsi_common.h"
#include "wsi_common_entrypoints.h"
#if DETECT_OS_ANDROID
#include <dlfcn.h>
#include <elf.h>
#include <link.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Android AdrenoTools loads libvulkan from a memfd in a separate namespace.
 * Resolve an exported symbol in the already loaded caller, without reopening
 * a different loader or modifying executable memory. */
static void *
radv_loaded_elf_symbol(const void *base_pointer, const char *name)
{
   const uintptr_t base = (uintptr_t)base_pointer;
   const Elf64_Ehdr *header = base_pointer;
   if (memcmp(header->e_ident, ELFMAG, SELFMAG) || header->e_ident[EI_CLASS] != ELFCLASS64)
      return NULL;
   const Elf64_Phdr *phdr = (const void *)(base + header->e_phoff);
   const Elf64_Dyn *dynamic = NULL;
   for (unsigned i = 0; i < header->e_phnum; i++)
      if (phdr[i].p_type == PT_DYNAMIC)
         dynamic = (const void *)(base + phdr[i].p_vaddr);
   if (!dynamic)
      return NULL;
   const Elf64_Sym *symbols = NULL;
   const char *strings = NULL;
   const uint32_t *hash = NULL, *gnu_hash = NULL;
   size_t strings_size = 0;
   for (const Elf64_Dyn *entry = dynamic; entry->d_tag != DT_NULL; entry++) {
      const uintptr_t pointer = entry->d_un.d_ptr >= base ? entry->d_un.d_ptr : base + entry->d_un.d_ptr;
      switch (entry->d_tag) {
      case DT_SYMTAB: symbols = (const void *)pointer; break;
      case DT_STRTAB: strings = (const void *)pointer; break;
      case DT_STRSZ: strings_size = entry->d_un.d_val; break;
      case DT_HASH: hash = (const void *)pointer; break;
      case DT_GNU_HASH: gnu_hash = (const void *)pointer; break;
      default: break;
      }
   }
   if (!symbols || !strings || !strings_size)
      return NULL;
   unsigned count = hash ? hash[1] : 0;
   if (!count && gnu_hash) {
      const unsigned buckets_count = gnu_hash[0], first_symbol = gnu_hash[1], bloom_size = gnu_hash[2];
      const uint32_t *buckets = (const void *)((const uint64_t *)(gnu_hash + 4) + bloom_size);
      const uint32_t *chains = buckets + buckets_count;
      count = first_symbol;
      for (unsigned i = 0; i < buckets_count; i++) {
         unsigned index = buckets[i];
         if (index < first_symbol)
            continue;
         while (!(chains[index - first_symbol] & 1))
            index++;
         count = MAX2(count, index + 1);
      }
   }
   for (unsigned i = 0; i < count; i++) {
      if (symbols[i].st_shndx != SHN_UNDEF && symbols[i].st_name < strings_size &&
          !strcmp(strings + symbols[i].st_name, name))
         return (void *)(base + symbols[i].st_value);
   }
   return NULL;
}

struct radv_android_loader_search {
   PFN_vkGetInstanceProcAddr get;
   unsigned score;
};

static int
radv_find_android_loader(struct dl_phdr_info *info, size_t size, void *data)
{
   (void)size;
   struct radv_android_loader_search *search = data;
   if (!info->dlpi_addr || !info->dlpi_name || !strstr(info->dlpi_name, "libvulkan.so"))
      return 0;
   const unsigned score = strstr(info->dlpi_name, "/memfd:") ? 2 : 1;
   if (score <= search->score)
      return 0;
   PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)
      radv_loaded_elf_symbol((const void *)info->dlpi_addr, "vkGetInstanceProcAddr");
   if (!get || get == radv_GetInstanceProcAddr)
      return 0;
   search->get = get;
   search->score = score;
   return 0;
}
#endif

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
radv_GetDeviceProcAddr(VkDevice _device, const char *name)
{
   VK_FROM_HANDLE(radv_device, device, _device);
#if DETECT_OS_ANDROID
   if (device && name && !strcmp(name, "vkWaitForPresentKHR")) {
      simple_mtx_lock(&device->blit_queue_mtx);
      Dl_info owner;
      bool owner_found = dladdr(__builtin_return_address(0), &owner) && owner.dli_fname;
      if (getenv("QUASAR_WSI_TRACE"))
         fprintf(stderr, "quasar-wsi: gdpa caller=%s\n", owner_found ? owner.dli_fname : "unknown");
      if (!device->android_loader_gipa && owner_found &&
          strstr(owner.dli_fname, "libvulkan")) {
         PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)radv_loaded_elf_symbol(owner.dli_fbase, "vkGetInstanceProcAddr");
         if (get != radv_GetInstanceProcAddr)
            device->android_loader_gipa = get;
      }
      if (!device->android_loader_gipa) {
         struct radv_android_loader_search search = {0};
         dl_iterate_phdr(radv_find_android_loader, &search);
         device->android_loader_gipa = search.get;
      }
      simple_mtx_unlock(&device->blit_queue_mtx);
   }
#endif
   return device ? vk_device_get_proc_addr(&device->vk, name) : NULL;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_WaitForPresentKHR(VkDevice _device, VkSwapchainKHR swapchain, uint64_t present_id, uint64_t timeout)
{
#if DETECT_OS_ANDROID
   VK_FROM_HANDLE(radv_device, device, _device);
   /* Android replaces loaderMagic on dispatchable objects and owns its native
    * swapchains. Their handles must never enter Mesa's headless WSI casts.
    * Use Android's present-wait dispatcher, preserving the ID and timeout. */
   if (device->vk.base._loader_data.loaderMagic != ICD_LOADER_MAGIC) {
      VkInstance instance = radv_instance_to_handle(radv_physical_device_instance(radv_device_physical(device)));
      PFN_vkWaitForPresent2KHR wait = device->android_loader_gipa ?
         (PFN_vkWaitForPresent2KHR)device->android_loader_gipa(instance, "vkWaitForPresent2KHR") : NULL;
      if (getenv("QUASAR_WSI_TRACE"))
         fprintf(stderr, "quasar-wsi: loader=%s wait2=%s\n", device->android_loader_gipa ? "yes" : "no", wait ? "yes" : "no");
      if (!wait)
         return VK_ERROR_EXTENSION_NOT_PRESENT;
      const VkPresentWait2InfoKHR info = {.sType = VK_STRUCTURE_TYPE_PRESENT_WAIT_2_INFO_KHR,
                                          .presentId = present_id, .timeout = timeout};
      return wait(_device, swapchain, &info);
   }
#endif
   return wsi_WaitForPresentKHR(_device, swapchain, present_id, timeout);
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
radv_wsi_proc_addr(VkPhysicalDevice physicalDevice, const char *pName)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);
   const struct radv_instance *instance = radv_physical_device_instance(pdev);
   return vk_instance_get_proc_addr_unchecked(&instance->vk, pName);
}

static void
radv_wsi_set_memory_ownership(VkDevice _device, VkDeviceMemory _mem, VkBool32 ownership)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(radv_device_memory, mem, _mem);

   device->ws->buffer_make_resident(device->ws, mem->bo, ownership);
}

static struct vk_queue *
radv_wsi_get_prime_blit_queue(VkDevice _device)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   struct radv_physical_device *pdev = radv_device_physical(device);
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   simple_mtx_lock(&device->blit_queue_mtx);

   if (device->private_sdma_queue != VK_NULL_HANDLE) {
      simple_mtx_unlock(&device->blit_queue_mtx);
      return &device->private_sdma_queue->vk;
   }

   /* The supported Xclipse SGPU models have no usable SDMA engine. The
    * Samsung kernel rejects submissions on that ring, so WSI blits stay on
    * the graphics/present queue. */
   if (pdev->info.gfx_level >= GFX9 && !RADV_DEBUG(instance, NO_DMA_BLIT) &&
       !quasar_soc_is_supported_xclipse(pdev->info.xclipse_model)) {

      uint32_t queue_family_index = pdev->num_queues;
      for (uint32_t i = 0; i < pdev->num_queues; i++) {
         if (pdev->vk_queue_to_radv[i] == RADV_QUEUE_TRANSFER) {
            queue_family_index = i;
            break;
         }
      }

      if (queue_family_index == pdev->num_queues) {
         assert(pdev->num_queues < RADV_MAX_QUEUE_FAMILIES);
         pdev->vk_queue_to_radv[pdev->num_queues++] = RADV_QUEUE_TRANSFER;
      }

      const VkDeviceQueueCreateInfo queue_create = {
         .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
         .queueFamilyIndex = queue_family_index,
         .queueCount = 1,
      };

      device->private_sdma_queue =
         vk_zalloc(&device->vk.alloc, sizeof(struct radv_queue), 8, VK_SYSTEM_ALLOCATION_SCOPE_DEVICE);
      if (!device->private_sdma_queue) {
         simple_mtx_unlock(&device->blit_queue_mtx);
         return NULL;
      }

      VkResult result = radv_queue_init(device, device->private_sdma_queue, 0, &queue_create, NULL);
      if (result == VK_SUCCESS) {
         simple_mtx_unlock(&device->blit_queue_mtx);
         return &device->private_sdma_queue->vk;
      } else {
         vk_free(&device->vk.alloc, device->private_sdma_queue);
         device->private_sdma_queue = VK_NULL_HANDLE;
      }
   }

   simple_mtx_unlock(&device->blit_queue_mtx);
   return NULL;
}

VkResult
radv_init_wsi(struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   VkResult result =
      wsi_device_init(&pdev->wsi_device, radv_physical_device_to_handle(pdev), radv_wsi_proc_addr, &instance->vk.alloc,
                      pdev->wsi_master_fd, &pdev->drirc.options, &(struct wsi_device_options){.sw_device = false});
   if (result != VK_SUCCESS)
      return result;

   pdev->wsi_device.supports_modifiers = true;
   pdev->wsi_device.set_memory_ownership = radv_wsi_set_memory_ownership;
   pdev->wsi_device.get_blit_queue = radv_wsi_get_prime_blit_queue;

   for (uint32_t i = 0; i < ARRAY_SIZE(pdev->wsi_device.supports_protected); i++) {
      pdev->wsi_device.supports_protected[i] = radv_tmz_enabled(pdev);
   }

   wsi_device_setup_syncobj_fd(&pdev->wsi_device, pdev->wsi_syncobj_fd);

   pdev->vk.wsi_device = &pdev->wsi_device;

   return VK_SUCCESS;
}

void
radv_finish_wsi(struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   if (!pdev->vk.wsi_device)
      return;

   pdev->vk.wsi_device = NULL;
   wsi_device_finish(&pdev->wsi_device, &instance->vk.alloc);
}
