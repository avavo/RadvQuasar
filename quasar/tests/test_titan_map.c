/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "ac_titan_kmap.h"

int main(void)
{
    uint32_t (*maps[])(uint32_t) = {
        ac_titan_kmap_ctx, ac_titan_kmap_sh, ac_titan_kmap_ucfg
    };
    assert(ac_titan_kmap_ctx(0x000) == 0x019);
    assert(ac_titan_kmap_ctx(0x08e) == 0x37a);
    assert(ac_titan_kmap_ctx(0x08f) == 0x37b);
    for (unsigned space = 0; space < 3; ++space) {
        uint32_t occupied[32] = {0};
        for (uint32_t source = 0; source < 1024; ++source) {
            uint32_t target = maps[space](source);
            assert(target < 1024);
            if (target == source) continue;
            uint32_t bit = 1u << (target % 32);
            assert(!(occupied[target / 32] & bit));
            occupied[target / 32] |= bit;
        }
    }
    puts("TITAN register map checks passed");
    return 0;
}
