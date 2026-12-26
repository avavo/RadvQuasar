"""Exercise shader-part cache failure handling with mocked set operations."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--zig', type=Path, help='Use Zig as the host C compiler')
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
text = (root / 'mesa/src/amd/vulkan/radv_shader.c').read_text(encoding='utf-8')
start = text.index('struct radv_shader_part *\nradv_shader_part_cache_get(')
end = text.index('{', start) + 1
depth = 1
while depth:
    depth += (text[end] == '{') - (text[end] == '}')
    end += 1
function = text[start:end]

prefix = r'''
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
struct radv_device { int unused; };
struct radv_shader_part { int key; };
struct set_entry { const void *key; };
struct set { struct set_entry entry; bool present, fail; };
struct mutex { bool locked; };
struct radv_shader_part_cache_ops {
   uint32_t (*hash)(const void *);
   struct radv_shader_part *(*create)(struct radv_device *, const void *);
};
struct radv_shader_part_cache {
   struct mutex lock;
   struct radv_shader_part_cache_ops *ops;
   struct set entries;
};
static struct radv_shader_part part;
static bool fail_create;
static unsigned creates;
static uint32_t hash_key(const void *key) { return *(const unsigned *)key; }
static struct radv_shader_part *create(struct radv_device *device, const void *key) {
   (void)device; (void)key; creates++; return fail_create ? NULL : &part;
}
static struct set_entry *_mesa_set_search_or_add_pre_hashed(struct set *set, uint32_t hash,
                                                            const void *key, bool *found) {
   (void)hash;
   if (set->fail) return NULL;
   *found = set->present;
   if (!set->present) { set->present = true; set->entry.key = key; }
   return &set->entry;
}
static void _mesa_set_remove(struct set *set, struct set_entry *entry) {
   assert(entry == &set->entry && set->present); set->present = false;
}
static void simple_mtx_lock(struct mutex *m) { assert(!m->locked); m->locked = true; }
static void simple_mtx_unlock(struct mutex *m) { assert(m->locked); m->locked = false; }
static struct radv_shader_part *radv_shader_part_from_cache_entry(const void *key) {
   return (struct radv_shader_part *)((const char *)key - offsetof(struct radv_shader_part, key));
}
'''
suffix = r'''
int main(void) {
   struct radv_device device = {0};
   struct radv_shader_part_cache_ops ops = {hash_key, create};
   struct radv_shader_part_cache cache = {.ops = &ops};
   struct set local = {0}, other = {0};
   unsigned key = 7;
   assert(!radv_shader_part_cache_get(&device, NULL, &local, &key));
   cache.ops = NULL;
   assert(!radv_shader_part_cache_get(&device, &cache, &local, &key));
   cache.ops = &ops; local.fail = true;
   assert(!radv_shader_part_cache_get(&device, &cache, &local, &key));
   assert(!local.present && !cache.lock.locked);
   local.fail = false; cache.entries.fail = true;
   assert(!radv_shader_part_cache_get(&device, &cache, &local, &key));
   assert(!local.present && !cache.lock.locked);
   cache.entries.fail = false; fail_create = true;
   assert(!radv_shader_part_cache_get(&device, &cache, &local, &key));
   assert(!local.present && !cache.entries.present && !cache.lock.locked);
   fail_create = false;
   assert(radv_shader_part_cache_get(&device, &cache, &local, &key) == &part);
   assert(radv_shader_part_cache_get(&device, &cache, &local, &key) == &part);
   assert(radv_shader_part_cache_get(&device, &cache, &other, &key) == &part);
   assert(creates == 2 && !cache.lock.locked);
   puts("Shader part cache failure paths: PASS");
   return 0;
}
'''
compiler = [str(args.zig), 'cc'] if args.zig else shlex.split(os.environ.get('CC', 'cc'))
with tempfile.TemporaryDirectory(prefix='quasar-shader-cache-') as temp:
    source = Path(temp) / 'test.c'
    exe = Path(temp) / ('test.exe' if os.name == 'nt' else 'test')
    source.write_text(prefix + '\n' + function + '\n' + suffix, encoding='utf-8')
    subprocess.run([*compiler, '-std=c11', '-Wall', '-Wextra', '-Werror', str(source), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
