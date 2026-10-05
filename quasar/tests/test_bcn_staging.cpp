#include "buffer.hpp"
#include <cstdio>
#include <cstdlib>

std::recursive_mutex global_lock;
static struct device test_device{};
struct device *get_device(VkDevice) { return &test_device; }
static unsigned fail_step, destroy_count, free_count, allocate_count;
static uint32_t type_bits;
static VkDeviceSize requested;
static uint32_t expected_type;
static void check(bool value) { if (!value) std::abort(); }
static VkResult VKAPI_CALL create_buffer(VkDevice, const VkBufferCreateInfo *info,
    const VkAllocationCallbacks *, VkBuffer *buffer) {
    requested=info->size;
    check((info->usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)!=0);
    if (fail_step==1) return VK_ERROR_OUT_OF_HOST_MEMORY;
    *buffer=reinterpret_cast<VkBuffer>(uintptr_t(1)); return VK_SUCCESS;
}
static void VKAPI_CALL requirements(VkDevice, VkBuffer, VkMemoryRequirements *info) {
    *info={4096,256,type_bits};
}
static VkResult VKAPI_CALL allocate(VkDevice, const VkMemoryAllocateInfo *info,
    const VkAllocationCallbacks *, VkDeviceMemory *memory) {
    allocate_count++;
    check(info->allocationSize==4096 && info->memoryTypeIndex==expected_type);
    if (fail_step==2) return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    *memory=reinterpret_cast<VkDeviceMemory>(uintptr_t(2)); return VK_SUCCESS;
}
static VkResult VKAPI_CALL bind(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize offset) {
    check(offset==0);
    return fail_step==3 ? VK_ERROR_OUT_OF_DEVICE_MEMORY : VK_SUCCESS;
}
static void VKAPI_CALL destroy(VkDevice, VkBuffer, const VkAllocationCallbacks *) { destroy_count++; }
static void VKAPI_CALL free_memory(VkDevice, VkDeviceMemory, const VkAllocationCallbacks *) { free_count++; }

int main() {
    test_device.memoryProperties.memoryTypeCount=4;
    test_device.memoryProperties.memoryTypes[0].propertyFlags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    test_device.memoryProperties.memoryTypes[2].propertyFlags=VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    auto &t=test_device.table;
    t.CreateBuffer=create_buffer; t.GetBufferMemoryRequirements=requirements; t.AllocateMemory=allocate;
    t.BindBufferMemory=bind; t.DestroyBuffer=destroy; t.FreeMemory=free_memory;
    unsigned tests=0;
    for (unsigned scenario=0; scenario<7; scenario++) {
        fail_step=scenario<4?scenario:0;
        type_bits=scenario==4?0:scenario==5?1:4;
        expected_type=scenario==5?0:2;
        destroy_count=free_count=allocate_count=0;
        VkDeviceSize size=scenario==6?0:17;
        auto result=create_staging_buffer(&test_device,size);
        bool success=scenario==0||scenario==5;
        check(bool(result)==success);
        if (success) check(result->size==17 && requested==17 && destroy_count==0 && free_count==0);
        else if (scenario==1||scenario==6) check(destroy_count==0 && free_count==0 && allocate_count==0);
        else check(destroy_count==1 && free_count==(scenario==3?1u:0u));
        tests++;
    }
    std::printf("bcn_staging_unit=PASS cases=%u requirements_size=1 type_bits=1 fallback=1 failure_cleanup=1 zero_size=1 gpu_tested=0\n",tests);
}
