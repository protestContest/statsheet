#include "kit.h"
#include <sys/mman.h>
#include <stdio.h>
#include <stdlib.h>

/*
The GBA's memory map, recreated at the same addresses: the engine and the kit
use fixed addresses for IO registers, VRAM, OAM, palette RAM and save memory,
and the heap lives in EWRAM (the linker places __HEAP_START__ at 0x02000000).
Mapping them makes the real kit code (canvas, text, sprites, input) run
unchanged against plain memory.
*/

static void MapRegion(u32 addr, u32 size, int sharing)
{
  void *p = mmap((void*)addr, size, PROT_READ | PROT_WRITE,
      sharing | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  if (p != (void*)addr) {
    fprintf(stderr, "harness: can't map 0x%08x\n", addr);
    exit(3);
  }
}

extern i32 __HEAP_START__[];
extern i32 __HEAP_END__[];

__attribute__((constructor(101)))
static void MapGBA(void)
{
  MapRegion(0x02000000, 0x40000, MAP_PRIVATE);    // EWRAM: the heap
  MapRegion(0x03000000, 0x8000, MAP_PRIVATE);     // IWRAM: the interrupt vector
  MapRegion(0x04000000, 0x1000000, MAP_PRIVATE);  // IO registers, incl. mGBA's
  MapRegion(0x05000000, 0x1000, MAP_PRIVATE);     // palette RAM
  MapRegion(0x06000000, 0x18000, MAP_PRIVATE);    // VRAM
  MapRegion(0x07000000, 0x1000, MAP_PRIVATE);     // OAM
  // save memory is shared across the test processes, so one test process
  // can save and another, booted fresh, load
  MapRegion(0x0E000000, 0x10000, MAP_SHARED);

  // what crt0 does: one free block spanning the heap
  u32 words = (u32)(__HEAP_END__ - __HEAP_START__);
  __HEAP_START__[0] = -(i32)(words - 1);

  // no keys held (the register is active-low)
  *(volatile u16*)0x04000130 = 0x03FF;
}

// SRAM starts erased, as a fresh cartridge's does
void EraseSaveMemory(void)
{
  for (u32 i = 0; i < 0x10000; i++) ((volatile u8*)0x0E000000)[i] = 0xFF;
}
