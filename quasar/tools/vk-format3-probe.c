/* Format-feature probe for BC1-BC7 as DXVK 2.x sees them.
 *
 *   vk-format3-probe <icd.so|system>
 *
 * DXVK 2.x reads format features only from VkFormatProperties3 (chained to
 * vkGetPhysicalDeviceFormatProperties2) and refuses an SRV whose format lacks
 * SAMPLED_IMAGE there, while it creates the texture after a successful
 * vkGetPhysicalDeviceImageFormatProperties2. This prints, per BC format, the
 * legacy query, the legacy half of Properties2, VkFormatProperties3 and the
 * image-format query DXVK makes for a mutable BC texture, so a launcher Wrapper
 * that patches only one of them shows up. pEngineName is "DXVK" like the game.
 */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

static const struct { VkFormat format; const char *name; } formats[] = {
    {VK_FORMAT_R8G8B8A8_UNORM, "rgba8"},
    {VK_FORMAT_BC1_RGB_UNORM_BLOCK, "bc1rgb"},   {VK_FORMAT_BC1_RGBA_UNORM_BLOCK, "bc1"},
    {VK_FORMAT_BC1_RGBA_SRGB_BLOCK, "bc1s"},     {VK_FORMAT_BC2_UNORM_BLOCK, "bc2"},
    {VK_FORMAT_BC2_SRGB_BLOCK, "bc2s"},          {VK_FORMAT_BC3_UNORM_BLOCK, "bc3"},
    {VK_FORMAT_BC3_SRGB_BLOCK, "bc3s"},          {VK_FORMAT_BC4_UNORM_BLOCK, "bc4"},
    {VK_FORMAT_BC4_SNORM_BLOCK, "bc4sn"},        {VK_FORMAT_BC5_UNORM_BLOCK, "bc5"},
    {VK_FORMAT_BC5_SNORM_BLOCK, "bc5sn"},        {VK_FORMAT_BC6H_UFLOAT_BLOCK, "bc6u"},
    {VK_FORMAT_BC6H_SFLOAT_BLOCK, "bc6s"},       {VK_FORMAT_BC7_UNORM_BLOCK, "bc7"},
    {VK_FORMAT_BC7_SRGB_BLOCK, "bc7s"},
};

int main(int argc, char **argv)
{
    if (argc != 2) {
        puts("usage: vk-format3-probe <icd.so|system>");
        return 2;
    }
    const int system = !strcmp(argv[1], "system");
    void *lib = dlopen(system ? "libvulkan.so" : argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        printf("FAIL dlopen %s\n", dlerror());
        return 1;
    }
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib,
        system ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    if (!gipa)
        return 1;
#define IPROC(inst, n) PFN_##n n = (PFN_##n)gipa(inst, #n)
    IPROC(NULL, vkCreateInstance);
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "re2.exe",
                             .pEngineName = "DXVK", .engineVersion = VK_MAKE_VERSION(2, 7, 1),
                             .apiVersion = VK_API_VERSION_1_3};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VkInstance inst;
    VkResult r = vkCreateInstance(&ici, NULL, &inst);
    if (r != VK_SUCCESS) {
        printf("FAIL vkCreateInstance=%d\n", r);
        return 1;
    }
    IPROC(inst, vkEnumeratePhysicalDevices);
    IPROC(inst, vkGetPhysicalDeviceProperties2);
    IPROC(inst, vkGetPhysicalDeviceFeatures);
    IPROC(inst, vkGetPhysicalDeviceFormatProperties);
    IPROC(inst, vkGetPhysicalDeviceFormatProperties2);
    IPROC(inst, vkGetPhysicalDeviceImageFormatProperties2);
    uint32_t n = 1;
    VkPhysicalDevice phys;
    vkEnumeratePhysicalDevices(inst, &n, &phys);
    if (!n)
        return 1;

    VkPhysicalDeviceDriverProperties drv = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceProperties2 props = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &drv};
    vkGetPhysicalDeviceProperties2(phys, &props);
    VkPhysicalDeviceFeatures feats;
    vkGetPhysicalDeviceFeatures(phys, &feats);
    printf("device=\"%s\" driverID=%u driverName=\"%s\" textureCompressionBC=%u\n",
           props.properties.deviceName, drv.driverID, drv.driverName, feats.textureCompressionBC);

    int dxvk_srv_fail = 0;
    for (unsigned i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
        VkFormat f = formats[i].format;
        VkFormatProperties legacy = {0};
        vkGetPhysicalDeviceFormatProperties(phys, f, &legacy);
        VkFormatProperties3 p3 = {.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
        VkFormatProperties2 p2 = {.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, .pNext = &p3};
        vkGetPhysicalDeviceFormatProperties2(phys, f, &p2);

        /* The image DXVK creates for a BC texture with an sRGB/UNORM family. */
        VkImageFormatProperties2 ifp = {.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2};
        VkPhysicalDeviceImageFormatInfo2 ifi = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2, .format = f,
            .type = VK_IMAGE_TYPE_2D, .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            .flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT | VK_IMAGE_CREATE_EXTENDED_USAGE_BIT};
        VkResult ir = vkGetPhysicalDeviceImageFormatProperties2(phys, &ifi, &ifp);

        const VkFormatFeatureFlags2 sampled = VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT;
        int image_ok = ir == VK_SUCCESS;
        int dxvk_sampled = ((p3.optimalTilingFeatures | p3.linearTilingFeatures) & sampled) != 0;
        /* DXVK creates the texture (image query OK) but refuses the SRV. */
        int mismatch = image_ok && !dxvk_sampled;
        dxvk_srv_fail |= mismatch;
        printf("format=%-6s vk=%3u legacy_opt=0x%x p2_opt=0x%x p3_opt=0x%llx p3_lin=0x%llx image2=%d max2d=%u dxvk_srv=%s\n",
               formats[i].name, (unsigned)f, legacy.optimalTilingFeatures, p2.formatProperties.optimalTilingFeatures,
               (unsigned long long)p3.optimalTilingFeatures, (unsigned long long)p3.linearTilingFeatures, ir,
               ifp.imageFormatProperties.maxExtent.width,
               mismatch ? "FAIL(texture ok, no SAMPLED in Properties3)" : dxvk_sampled ? "ok" : "unsupported");
    }
    printf("format3_probe=%s\n", dxvk_srv_fail ? "MISMATCH" : "CONSISTENT");
    return dxvk_srv_fail ? 1 : 0;
}
