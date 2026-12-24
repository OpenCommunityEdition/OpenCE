#pragma once
#include <stddef.h>
#include <stdint.h>

#define HALO_MACOS_BIAS UINT64_C(0x10000000000)
#define HALO_ARENA_SIZE UINT64_C(0x100000000)
#define guest_code_pointer guest_pointer
#define HALO_MACOS_PAGE 16384u
static inline void *guest_pointer(uint64_t p) {
    return p ? (void *)(HALO_MACOS_BIAS | (uint32_t)p) : NULL;
}
