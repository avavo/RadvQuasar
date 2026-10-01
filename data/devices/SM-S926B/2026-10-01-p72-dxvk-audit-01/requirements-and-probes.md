# P7.2 — advertisement checks against pinned DXVK

This is not a compatibility or CTS PASS.

| DXVK | stock missing | Quasar missing |
| --- | --- | --- |
| [v2.7.1](https://github.com/doitsujin/dxvk/blob/c3dd74be6baec53786d4e064a572185b70347a17/src/dxvk/dxvk_device_info.cpp) | maxPushConstantsSize>=256, VkPhysicalDeviceFeatures.textureCompressionBC, VkPhysicalDeviceMaintenance5Features.maintenance5 | VkPhysicalDeviceFeatures.textureCompressionBC, VK_KHR_swapchain |
| [v3.1.1](https://github.com/doitsujin/dxvk/blob/b1a1c99ab52b687cf950d62c88bc2fa316b41663/src/dxvk/dxvk_device_info.cpp) | maxPushConstantsSize>=256, VkPhysicalDeviceFeatures.textureCompressionBC, VK_KHR_load_store_op_none, VkPhysicalDeviceMaintenance5Features.maintenance5, VkPhysicalDeviceMaintenance6Features.maintenance6 | VkPhysicalDeviceFeatures.textureCompressionBC, VK_KHR_swapchain |

## Executed probes

| Case | default stock | default Quasar | wave64 stock | wave64 Quasar |
| --- | --- | --- | --- | --- |
| descriptor_array_dynamic | PASS | PASS | PASS | PASS |
| null_buffer | PASS | PASS | PASS | PASS |
| null_image | PASS | FAIL | PASS | PASS |
| null_texel | PASS | FAIL | PASS | PASS |
| robust_buffer | PASS | PASS | PASS | PASS |
| robust_image | PASS | FAIL | PASS | PASS |
| robust_texel | PASS | FAIL | PASS | PASS |
| xfb | PASS | FAIL | PASS | FAIL |
| xfb_resume | PASS | FAIL | PASS | FAIL |
