import importlib.util
from pathlib import Path
import unittest
import xml.etree.ElementTree as ET

spec = importlib.util.spec_from_file_location('gpuinfo_formats', Path(__file__).parents[1] / 'scripts/gpuinfo_formats.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class FormatCoverage(unittest.TestCase):
    def test_promoted_video_formats_and_extension_aliases(self):
        registry = ET.fromstring('''<registry>
          <enums name="VkFormat"><enum name="VK_FORMAT_UNDEFINED" value="0"/></enums>
          <feature api="vulkan,vulkansc" name="VK_BASE_VERSION_1_1"><require>
            <enum extends="VkFormat" extnumber="157" offset="7" name="VK_FORMAT_R10X6_UNORM_PACK16"/>
            <enum extends="VkFormat" extnumber="157" offset="13" name="VK_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16"/>
            <enum extends="VkFormat" extnumber="157" offset="17" name="VK_FORMAT_R12X4_UNORM_PACK16"/>
          </require></feature>
          <extensions><extension name="VK_KHR_sampler_ycbcr_conversion" number="157" supported="vulkan">
            <require><enum extends="VkFormat" alias="VK_FORMAT_R10X6_UNORM_PACK16" name="VK_FORMAT_R10X6_UNORM_PACK16_KHR"/></require>
          </extension></extensions>
        </registry>''')
        formats = module.collect_formats(registry)
        self.assertEqual(formats[1000156007], 'VK_FORMAT_R10X6_UNORM_PACK16')
        self.assertEqual(formats[1000156013], 'VK_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16')
        self.assertEqual(formats[1000156017], 'VK_FORMAT_R12X4_UNORM_PACK16')
        self.assertEqual(len(formats), 4)

    def test_non_vulkan_and_protected_definitions_are_excluded(self):
        registry = ET.fromstring('''<registry><enums name="VkFormat">
          <enum name="VK_FORMAT_UNDEFINED" value="0"/><enum name="VK_FORMAT_MAX_ENUM" value="0x7fffffff"/>
          </enums><feature api="vulkansc"><require><enum extends="VkFormat" name="SC" value="1"/></require></feature>
          <feature api="vulkan"><require api="vulkansc"><enum extends="VkFormat" name="SC2" value="2"/></require></feature>
          <extensions>
            <extension number="3" supported="vulkan" protect="GUARD"><require><enum extends="VkFormat" name="PROTECTED" offset="0"/></require></extension>
            <extension number="4" supported="vulkansc"><require><enum extends="VkFormat" name="SC3" offset="0"/></require></extension>
            <extension number="5" supported="vulkan"><require><enum extends="VkFormat" name="VALID" offset="2"/></require></extension>
          </extensions></registry>''')
        self.assertEqual(module.collect_formats(registry), {0: 'VK_FORMAT_UNDEFINED', 1000004002: 'VALID'})


if __name__ == '__main__':
    unittest.main()
