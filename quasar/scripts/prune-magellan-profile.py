import argparse
import hashlib
import json
from pathlib import Path
import re


parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--backup', type=Path, required=True)
args = parser.parse_args()
source = args.source.resolve()
if args.backup.exists():
    raise ValueError('Choose a new baseline backup directory')
original = {}
edits = {}


def read(name):
    if name not in original:
        original[name] = (source / name).read_bytes()
    return edits.get(name, original[name].decode().replace('\r\n', '\n'))


def replace(name, old, new):
    text = read(name)
    if old not in text:
        raise ValueError(f'Missing expected input in {name}: {old[:80]}')
    edits[name] = text.replace(old, new)


def cut_function(name, function):
    text = read(name)
    match = re.search(r'(?m)^(?:static )?(?:bool|void|const char \*)\s*\n' + function + r'\(', text)
    if not match:
        raise ValueError(f'Function not found: {function}')
    left = text.index('{', match.start())
    depth = 1
    right = left + 1
    while depth:
        depth += (text[right] == '{') - (text[right] == '}')
        right += 1
    edits[name] = text[:match.start()] + text[right:]


h = 'src/amd/common/ac_gpu_info.h'
text = read(h)
start = text.index('enum ac_xclipse_model {')
end = text.index('};', start) + 2
edits[h] = text[:start] + '''enum ac_xclipse_model {
   AC_XCLIPSE_NONE = 0,
   AC_XCLIPSE_940 = 3,
   AC_XCLIPSE_UNKNOWN = 8,
};''' + text[end:]
c = 'src/amd/common/ac_gpu_info.c'
text = read(c)
start = text.index('   /* CHIP_TITAN:')
end = text.index('   if (info->xclipse_model == AC_XCLIPSE_940 ||', start)
text = text[:start] + text[end:]
text = text.replace('info->xclipse_model == AC_XCLIPSE_940 || info->xclipse_model == AC_XCLIPSE_950 ||\n       info->xclipse_model == AC_XCLIPSE_960',
                    'info->xclipse_model == AC_XCLIPSE_940')
text = text.replace('   if (AC_MGFX_GEN(chip_rev) == 0 && AC_MGFX_MOD(chip_rev) == 0x60)\n      return AC_XCLIPSE_920;\n   if (AC_MGFX_GEN(chip_rev) == 1 && AC_MGFX_MOD(chip_rev) == 0x30)\n      return AC_XCLIPSE_530;\n', '')
text = text.replace('      if (!strcmp(soc, "s5e9925") || !strcmp(soc, "s5e9935"))\n         from_soc = AC_XCLIPSE_920;\n      else if (!strcmp(soc, "s5e8845"))\n         from_soc = AC_XCLIPSE_530;\n      else if (!strcmp(soc, "s5e9945"))',
                    '      if (!strcmp(soc, "s5e9945"))')
text = text.replace('             model == AC_XCLIPSE_920 ? "920" : model == AC_XCLIPSE_530 ? "530" :\n', '')
text = text.replace('bool ac_magellan_regmap_active = false;\nuint32_t ac_magellan_regmap_hits = 0;\n', '')
text = text.replace('      case CHIP_TITAN:\n', '')
edits[c] = text
cut_function(c, 'ac_magellan_report_split_run')
p = 'src/amd/vulkan/radv_physical_device.c'
cut_function(p, 'radv_titan_experimental')
cut_function(p, 'radv_xclipse_display_name')
text = read(p)
pos = text.index('static VkResult\nradv_physical_device_try_create')
text = text[:pos] + 'static const char *\nradv_xclipse_display_name(enum ac_xclipse_model model)\n{\n   return model == AC_XCLIPSE_940 ? "MAGELLAN" : NULL;\n}\n\n' + text[pos:]
start = text.index('   if (pdev->info.xclipse_model == AC_XCLIPSE_530')
end = text.index('\n   for (uint32_t p = RADEON_CTX_PRIORITY_LOW', start)
text = text[:start] + '''   if (pdev->info.xclipse_model != AC_XCLIPSE_NONE &&
       pdev->info.xclipse_model != AC_XCLIPSE_940) {
      result = vk_errorf(instance, VK_ERROR_INCOMPATIBLE_DRIVER, "Quasar supports Xclipse 940 only");
      goto fail;
   }
''' + text[end:]
edits[p] = text
q = 'src/amd/vulkan/radv_queue.c'
replace(q, '(pdev->info.xclipse_model == AC_XCLIPSE_530 ||\n                  pdev->info.xclipse_model == AC_XCLIPSE_940)',
           '(pdev->info.xclipse_model == AC_XCLIPSE_940)')
replace(q, '#include "radv_xclipse_ctxinit.h"\n', '')
replace(q, 'MAX2(ARRAY_SIZE(radv_xclipse_ctx_init), ARRAY_SIZE(radv_xclipse_ctx_init_940))',
           'ARRAY_SIZE(radv_xclipse_ctx_init_940)')
replace(q, '      } else {\n         for (unsigned ci = 0; ci < ARRAY_SIZE(radv_xclipse_ctx_init); ci++)\n            ac_pm4_set_reg(pm4, radv_xclipse_ctx_init[ci].reg, radv_xclipse_ctx_init[ci].val);\n      }', '      }')
replace(q, 'ARRAY_SIZE(radv_xclipse_ctx_init)', 'ARRAY_SIZE(radv_xclipse_ctx_init_940)')
f = 'src/amd/common/amd_family.h'
text = read(f)
start = text.index('   /* Samsung Xclipse (AMD codenames')
end = text.index('\n', text.index('   CHIP_MAGELLAN,', start))
edits[f] = text[:start] + '   CHIP_MAGELLAN = CHIP_RAPHAEL_MENDOCINO + 2,' + text[end:]
replace('src/amd/common/amd_family.c', '   case CHIP_TITAN:\n', '')
regmap = '''#ifndef AC_MGFX2_REGMAP_H
#define AC_MGFX2_REGMAP_H
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include "sid.h"
#include "ac_mgfx2_kmap.h"
#ifdef __cplusplus
extern "C" {
#endif
int ac_xclipse_runcheck(void);
extern bool ac_mgfx2_regmap_active;
extern uint32_t ac_mgfx2_regmap_level;
extern bool ac_mgfx2_regmap_suppress;
extern int ac_mgfx2_cb_ext_slot;
extern int ac_mgfx2_cb_view_slot;
#define AC_MGFX2_MAPOVR_MAX 16
extern int ac_mgfx2_mapovr_n;
extern uint32_t ac_mgfx2_mapovr_src[AC_MGFX2_MAPOVR_MAX];
extern uint32_t ac_mgfx2_mapovr_dst[AC_MGFX2_MAPOVR_MAX];
void ac_mgfx2_regmap_set_level(uint32_t level);
void ac_mgfx2_mapovr_parse(void);
bool ac_mgfx2_regmap_validate(void);
void ac_mgfx2_report_split_run(uint32_t base, uint32_t dw, uint32_t num, uint32_t d0, uint32_t dk, uint32_t k);
static inline uint32_t ac_mgfx2_kmap_level(void) { return 3; }
static inline bool ac_mgfx2_db_active(void) {
   return ac_mgfx2_regmap_active && ac_mgfx2_regmap_level >= 10;
}
static inline uint32_t ac_mgfx2_ctx_dw(uint32_t dw) {
   for (int i = 0; i < ac_mgfx2_mapovr_n; i++)
      if (ac_mgfx2_mapovr_src[i] == dw) return ac_mgfx2_mapovr_dst[i];
   return ac_mgfx2_kmap_ctx(dw);
}
static inline uint32_t ac_mgfx2_sh_dw(uint32_t dw) { return ac_mgfx2_kmap_sh(dw); }
static inline bool ac_mgfx2_sh_suppressed(uint32_t reg) {
   if (!ac_mgfx2_regmap_active || ac_mgfx2_regmap_level < 2 || !ac_mgfx2_regmap_suppress) return false;
   uint32_t dw = (reg - SI_SH_REG_OFFSET) >> 2;
   return dw == 0x087 || dw == 0x081;
}
static inline bool ac_mgfx2_preamble_remap(void) {
   static int cached = -1;
   if (cached < 0) {
      const char *value = getenv("RADV_XCLIPSE_PREMAP");
      cached = value && value[0] ? atoi(value) != 0 : 1;
   }
   return cached != 0;
}
static inline uint32_t ac_mgfx2_remap_dw_quiet(uint32_t base, uint32_t dw) {
   if (!ac_mgfx2_regmap_active) return dw;
   if (base == SI_CONTEXT_REG_OFFSET) return ac_mgfx2_ctx_dw(dw);
   if (base == SI_SH_REG_OFFSET) return ac_mgfx2_sh_dw(dw);
   if (base == CIK_UCONFIG_REG_OFFSET) return ac_mgfx2_kmap_ucfg(dw);
   return dw;
}
static inline uint32_t ac_mgfx2_remap_dw(uint32_t base, uint32_t dw) {
   return ac_mgfx2_remap_dw_quiet(base, dw);
}
static inline void ac_mgfx2_check_run(uint32_t base, uint32_t dw, uint32_t num) {
   if (!ac_xclipse_runcheck() || !ac_mgfx2_regmap_active || num < 2) return;
   if (base == SI_CONTEXT_REG_OFFSET && dw == 0x10f) return;
   uint32_t d0 = ac_mgfx2_remap_dw_quiet(base, dw);
   for (uint32_t k = 1; k < num; k++) {
      uint32_t dk = ac_mgfx2_remap_dw_quiet(base, dw + k);
      if (dk != d0 + k) {
         ac_mgfx2_report_split_run(base, dw, num, d0, dk, k);
         return;
      }
   }
}
#ifdef __cplusplus
}
#endif
#endif
'''
license_header = read('src/amd/common/ac_magellan_regmap.h').split('*/', 1)[0] + '*/\n'
edits['src/amd/common/ac_mgfx2_regmap.h'] = license_header + regmap
old_map = read('src/amd/common/ac_titan_kmap.h')
edits['src/amd/common/ac_mgfx2_kmap.h'] = old_map.replace('ac_titan_', 'ac_mgfx2_').replace('AC_TITAN_', 'AC_MGFX2_')
for path in (source / 'src/amd').rglob('*'):
    if 'vpelib' in path.parts: continue
    if path.suffix not in ('.c', '.h', '.cpp') or not path.is_file(): continue
    name = path.relative_to(source).as_posix()
    if name in ('src/amd/common/ac_titan_regmap.h', 'src/amd/common/ac_titan_kmap.h', 'src/amd/common/ac_magellan_regmap.h'): continue
    text = read(name)
    changed = text.replace('#include "ac_magellan_regmap.h"\n', '')
    changed = changed.replace('ac_titan_', 'ac_mgfx2_').replace('AC_TITAN_', 'AC_MGFX2_').replace('RADV_TITAN_', 'RADV_MGFX2_')
    changed = changed.replace('ac_magellan_remap_dw(base, ac_mgfx2_remap_dw(base, dw))', 'ac_mgfx2_remap_dw(base, dw)')
    changed = changed.replace('   ac_magellan_check_run(base, dw, num);\n', '')
    changed = changed.replace('"[XCLIPSE] TITAN', '"[XCLIPSE] MGFX2')
    changed = re.sub(r'/\*[\s\S]*?\*/', lambda m: '' if re.search(r'\b(?:530|540|550|920|950|960|TITAN|Titan|titan)\b|CHIP_TITAN|ac_titan_', m.group()) else m.group(), changed)
    if name == 'src/amd/common/ac_descriptors.c':
        changed = changed.replace('      if (ac_mgfx2_tex_iterate256())\n         desc[6] |= S_00A018_ITERATE_256(1);\n', '')
    changed = re.sub(r'/\*[^*]*Magellan\x27s[\s\S]*?\*/', '', changed)
    if changed != text: edits[name] = changed
map_name = 'src/amd/common/ac_mgfx2_kmap.h'
edits[map_name] = re.sub(r'/\*[\s\S]*?\*/', lambda m: '' if re.search(r'\b(?:530|TITAN)\b', m.group()) else m.group(), edits[map_name])
for name in ('src/amd/common/ac_titan_regmap.h', 'src/amd/common/ac_titan_kmap.h', 'src/amd/common/ac_magellan_regmap.h',
             'src/amd/vulkan/radv_xclipse_ctxinit.h'):
    read(name)
    edits[name] = None
for name, content in edits.items():
    if content and re.search(r'AC_XCLIPSE_(?:530|540|550|920|950|960)|CHIP_TITAN|ac_titan_', content):
        raise ValueError(f'Remaining exclusive identity in {name}')
args.backup.mkdir(parents=True)
records = []
for name, content in edits.items():
    if name in original:
        backup = args.backup / name
        backup.parent.mkdir(parents=True, exist_ok=True)
        backup.write_bytes(original[name])
    target = source / name
    if content is None:
        target.unlink()
    else:
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(content.encode())
    records.append({'path': name, 'before_sha256': hashlib.sha256(original[name]).hexdigest() if name in original else None,
                    'after_sha256': hashlib.sha256(content.encode()).hexdigest() if content is not None else None})
(args.backup / 'manifest.json').write_text(json.dumps(records, indent=2) + '\n')
print(json.dumps({'changed': len(records), 'shared_kernel_offsets_preserved': True, 'backup': str(args.backup)}))
