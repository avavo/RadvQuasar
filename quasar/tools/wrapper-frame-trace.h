#pragma once
#include <stdint.h>
#include <stdbool.h>

struct wrapper_frame_scope {
   const char *api;
   uint64_t start;
   uint64_t object;
   uint64_t argument;
   int32_t result;
   bool marker;
};

struct wrapper_frame_scope wrapper_frame_begin(const char *, uint64_t, uint64_t, bool);
void wrapper_frame_end(struct wrapper_frame_scope *);
void wrapper_frame_gpu(uint64_t, unsigned, uint64_t, uint64_t, uint64_t, float, int);

#define WRAPPER_FRAME_SCOPE(api, object, argument, marker) \
   struct wrapper_frame_scope frame_scope __attribute__((cleanup(wrapper_frame_end))) = \
      wrapper_frame_begin(api, (uint64_t)(uintptr_t)(object), argument, marker)
