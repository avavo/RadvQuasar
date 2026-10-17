/* Quasar: VK_EXT_fragment_shader_interlock (POPS) on the Xclipse 940. Quasar exposes it, the
 * Samsung driver does not, so D3D12 games that see ROVs through vkd3d-proton take a path that has
 * never run on this chip (God of War Ragnarok renders Kratos' beard black).
 *
 *   vk-pops-probe <icd.so|system> <spv_dir> [noil]
 *
 * 64 full-screen triangles (one instanced draw) increment a per-pixel counter in a device-address
 * buffer inside beginInvocationInterlockARB/endInvocationInterlockARB; every pixel must end at 64.
 * "noil" runs the same shader without the critical section as a sensitivity control. */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#pragma clang diagnostic ignored "-Wmissing-field-initializers"

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <icd.so|system> <spv_dir> [noil]\n", argv[0]);
        return 2;
    }
    const bool interlock = !(argc > 3 && !strcmp(argv[3], "noil"));
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_3;

    static VkPhysicalDeviceBufferDeviceAddressFeatures bda = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES, .bufferDeviceAddress = VK_TRUE};
    static VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT fsi = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT, .pNext = &bda,
        .fragmentShaderPixelInterlock = VK_TRUE};
    static const char *const exts[] = {VK_EXT_FRAGMENT_SHADER_INTERLOCK_EXTENSION_NAME};
    probe_device_extensions = exts;
    probe_device_extension_count = 1;
    probe_device_features = &fsi;
    init_vulkan(argv[1]);

    const uint32_t w = 64, h = 64, draws = 64;
    PFN_vkGetBufferDeviceAddress get_bda = (PFN_vkGetBufferDeviceAddress)vkGetDeviceProcAddr(dev, "vkGetBufferDeviceAddress");
    if (!get_bda) return 1;
    VkBufferCreateInfo bci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = (VkDeviceSize)w * h * 4,
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkBuffer buf;
    VKC(vkCreateBuffer(dev, &bci, NULL, &buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(dev, buf, &req);
    uint32_t type = UINT32_MAX;
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++) {
        const VkMemoryPropertyFlags want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if ((req.memoryTypeBits & (1u << i)) && (memprops.memoryTypes[i].propertyFlags & want) == want) { type = i; break; }
    }
    if (type == UINT32_MAX) return 1;
    VkMemoryAllocateFlagsInfo af = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
        .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &af,
        .allocationSize = req.size, .memoryTypeIndex = type};
    VkDeviceMemory mem;
    VKC(vkAllocateMemory(dev, &ai, NULL, &mem));
    VKC(vkBindBufferMemory(dev, buf, mem, 0));
    uint32_t *counts;
    VKC(vkMapMemory(dev, mem, 0, VK_WHOLE_SIZE, 0, (void **)&counts));
    memset(counts, 0, (size_t)w * h * 4);
    VkBufferDeviceAddressInfo bai = {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = buf};
    const uint64_t addr = get_bda(dev, &bai);

    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", interlock ? "pops-il.frag" : "pops-noil.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    float pc[16] = {0};
    memcpy(&pc[0], &addr, 8);
    memcpy(&pc[2], &w, 4);
    pc[4] = 64.0f; /* loop count that widens the read-modify-write window */
    pc[12] = 0.0f;
    push(t.cb, pc);
    vkCmdDraw(t.cb, 3, draws, 0, 0);
    vkCmdEndRenderPass(t.cb);
    mem_barrier(t.cb);
    cb_submit(t.cb);

    unsigned bad = 0, min = UINT32_MAX, max = 0;
    for (uint32_t i = 0; i < w * h; i++) {
        bad += counts[i] != draws;
        if (counts[i] < min) min = counts[i];
        if (counts[i] > max) max = counts[i];
    }
    printf("POPSCASE interlock=%d draws=%u result=%s bad=%u/%u min=%u max=%u\n", interlock, draws,
           bad ? "FAIL" : "PASS", bad, w * h, min, max);
    return bad ? 1 : 0;
}
