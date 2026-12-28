/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

struct list_head { struct list_head *next, *prev; };
static void list_inithead(struct list_head *h) { h->next = h->prev = h; }
static void list_addtail(struct list_head *n, struct list_head *h)
{ n->prev = h->prev; n->next = h; h->prev->next = n; h->prev = n; }
static void list_add(struct list_head *n, struct list_head *h)
{ n->next = h->next; n->prev = h; h->next->prev = n; h->next = n; }
static void list_del(struct list_head *n)
{ n->prev->next = n->next; n->next->prev = n->prev; }
#define list_entry(p, type, member) ((type *)((char *)(p) - offsetof(type, member)))
#define list_first_entry(h, type, member) list_entry((h)->next, type, member)
#define list_for_each_entry(type, pos, head, member) \
   for (type *pos = list_first_entry(head, type, member); &pos->member != (head); \
        pos = list_entry(pos->member.next, type, member))
#define MAX2(a, b) ((a) > (b) ? (a) : (b))
#define align(a, b) (((a) + (b) - 1) & ~((b) - 1))
#define BITFIELD_MASK(n) ((1u << (n)) - 1)
#define RADV_SHADER_ALLOC_ALIGNMENT 16
#define RADV_SHADER_ALLOC_NUM_FREE_LISTS 1
static unsigned first_set(unsigned v) { return v ? (unsigned)__builtin_ctz(v) + 1 : 0; }
#define ffs(v) first_set(v)

struct radv_shader_arena;
union radv_shader_arena_block {
   struct list_head pool;
   struct {
      struct list_head list, freelist;
      struct radv_shader_arena *arena;
      uint32_t offset, size;
   };
};
struct radv_shader_arena { struct list_head list, entries; void *bo; };
struct radv_shader_free_list { unsigned size_mask; struct list_head free_lists[1]; };
struct fake_mutex { int held, locks, unlocks; };
struct radv_device {
   struct {
      struct fake_mutex mutex;
      struct radv_shader_free_list free_list, capture_replay_free_list;
      struct list_head arenas;
      unsigned shift;
   } shader_arenas;
   unsigned allocations, fail_at, destroyed;
   bool fail_create;
};
struct radv_physical_device { struct { unsigned gfx_level, instr_prefetch_distance; } info; };
static struct radv_physical_device physical;
static const struct radv_physical_device *radv_device_physical(struct radv_device *d)
{ (void)d; return &physical; }
static unsigned ac_align_shader_binary_for_prefetch(unsigned a, unsigned b, unsigned size)
{ (void)a; (void)b; return size; }
static void mtx_lock(struct fake_mutex *m) { assert(!m->held); m->held = 1; m->locks++; }
static void mtx_unlock(struct fake_mutex *m) { assert(m->held); m->held = 0; m->unlocks++; }
static unsigned get_size_class(unsigned size, bool round_up)
{ (void)size; (void)round_up; return 0; }
static void add_hole(struct radv_shader_free_list *f, union radv_shader_arena_block *h)
{ list_addtail(&h->freelist, &f->free_lists[0]); f->size_mask = 1; }
static void remove_hole(struct radv_shader_free_list *f, union radv_shader_arena_block *h)
{ list_del(&h->freelist); f->size_mask = f->free_lists[0].next != &f->free_lists[0]; }
static union radv_shader_arena_block *alloc_block_obj(struct radv_device *d)
{
   d->allocations++;
   return d->allocations == d->fail_at ? NULL : calloc(1, sizeof(union radv_shader_arena_block));
}
static void free_block_obj(struct radv_device *d, union radv_shader_arena_block *h)
{ assert(d->shader_arenas.mutex.held); list_del(&h->list); free(h); }
static void radv_bo_destroy(struct radv_device *d, void *owner, void *bo)
{ (void)owner; assert(d->shader_arenas.mutex.held); d->destroyed++; free(bo); }
static struct radv_shader_arena *
radv_create_shader_arena(struct radv_device *d, struct radv_shader_free_list *f, unsigned min_size,
                         unsigned arena_size, bool replayable, uint64_t va)
{
   (void)arena_size; (void)replayable; (void)va;
   assert(d->shader_arenas.mutex.held);
   if (d->fail_create) return NULL;
   struct radv_shader_arena *a = calloc(1, sizeof(*a));
   union radv_shader_arena_block *h = calloc(1, sizeof(*h));
   assert(a && h);
   a->bo = malloc(1); assert(a->bo);
   list_inithead(&a->entries);
   h->arena = a; h->size = MAX2(min_size, 256);
   list_addtail(&h->list, &a->entries);
   if (f) add_hole(f, h);
   return a;
}

/* The included functions are extracted directly from RADV by the test runner. */
#include "tested_shader_arena.inc"

static void init(struct radv_device *d)
{
   *d = (struct radv_device){0};
   list_inithead(&d->shader_arenas.arenas);
   list_inithead(&d->shader_arenas.free_list.free_lists[0]);
   list_inithead(&d->shader_arenas.capture_replay_free_list.free_lists[0]);
}
static void clean_arena(struct radv_shader_arena *a)
{
   while (a->entries.next != &a->entries) {
      union radv_shader_arena_block *b = list_first_entry(&a->entries, union radv_shader_arena_block, list);
      list_del(&b->list); free(b);
   }
   free(a->bo); free(a);
}
int main(void)
{
   struct radv_device d;
   init(&d);
   d.fail_create = true;
   assert(!radv_alloc_shader_memory(&d, 64, false, NULL));
   assert(!d.shader_arenas.mutex.held && d.shader_arenas.mutex.locks == d.shader_arenas.mutex.unlocks);

   init(&d);
   d.fail_at = 1; /* Split fails after creating the arena and its BO. */
   assert(!radv_alloc_shader_memory(&d, 64, false, NULL));
   assert(d.destroyed == 1 && !d.shader_arenas.free_list.size_mask);
   assert(!d.shader_arenas.mutex.held && d.shader_arenas.mutex.locks == d.shader_arenas.mutex.unlocks);

   init(&d);
   union radv_shader_arena_block *a = radv_alloc_shader_memory(&d, 64, false, &d);
   assert(a && !a->freelist.prev && (void *)a->freelist.next == &d);
   d.fail_at = d.allocations + 1; /* Existing free hole cannot be split. */
   assert(!radv_alloc_shader_memory(&d, 64, false, NULL));
   assert(!d.shader_arenas.mutex.held && !d.destroyed);
   d.fail_at = 0;
   assert(radv_alloc_shader_memory(&d, 64, false, NULL));
   struct radv_shader_arena *arena = list_first_entry(&d.shader_arenas.arenas, struct radv_shader_arena, list);
   clean_arena(arena);

   init(&d);
   mtx_lock(&d.shader_arenas.mutex);
   struct radv_shader_arena *split = radv_create_shader_arena(&d, NULL, 256, 0, false, 0);
   union radv_shader_arena_block *hole = list_first_entry(&split->entries, union radv_shader_arena_block, list);
   d.fail_at = 2; /* Right split allocation fails after the left one succeeds. */
   assert(!insert_block(&d, hole, 64, 32, NULL));
   assert(hole->offset == 0 && hole->size == 256 && hole->list.next == &split->entries);
   clean_arena(split);
   mtx_unlock(&d.shader_arenas.mutex);
   return 0;
}
