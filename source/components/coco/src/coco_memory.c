// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_memory.c
//      Purpose :   The memory, as the SAM maps it, and the 6809
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      $0000 RAM, $8000 Extended BASIC, $A000 BASIC, $C000 a cartridge, $FF00 the chips. With the SAM's TY, RAM is
//      over all but the chips. The vectors are always BASIC's : $BFF0.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "coco_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define SAM_P1          (0x0400)                                                    // The top 32K of RAM at the bottom
#define SAM_TY          (0x8000)                                                    // All RAM
#define PAGE            (0x2000)
#define CHIPS           (0xFF00)

COCOMEMORY cocoMemory;
static uint8_t *ram64K;
CPU6809STATE cpu6809;

#define CPU_FETCH(cpu,address)      (cocoMemory.read[(address) / COCO_PAGE][(address) & (COCO_PAGE - 1)])
#define CPU_READ(cpu,address)       (((address) >= CHIPS) ? CCOReadChip(address) : CPU_FETCH(cpu,address))
#define CPU_WRITE(cpu,address,data) { if ((address) >= CHIPS) CCOWriteChip(address,data); \
                                      else cocoMemory.write[(address) / COCO_PAGE][(address) & (COCO_PAGE - 1)] = (data); }
#define CPU_READ_AT(cpu,address,next) (((address) >= CHIPS) ? ((cpu)->pc = (next),CCOReadChip(address)) : CPU_FETCH(cpu,address)) // (coco_gime.c looks at it.)
#include "cpu_execute.h"

static uint8_t *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    #endif
}

bool MEMInitialise(void) {
    cocoMemory.ram = ram64K = _Allocate(COCO_RAM);
    #ifdef RUNTIME
    cocoMemory.all = calloc(1,COCO3_RAM);
    #else
    cocoMemory.all = heap_caps_calloc(1,COCO3_RAM,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
    cocoMemory.nothing = _Allocate(PAGE);cocoMemory.nowhere = _Allocate(PAGE);
    if (cocoMemory.ram == NULL || cocoMemory.all == NULL || cocoMemory.nothing == NULL || cocoMemory.nowhere == NULL) return false;
    memset(cocoMemory.nothing,0xFF,PAGE);
    return true;
}

void KEEPINRAM(MEMSet)(int page,const uint8_t *read,uint8_t *write) {
    const int to = page * (PAGE / COCO_PAGE);
    if (read == NULL) read = cocoMemory.nothing;
    if (write == NULL) write = cocoMemory.nowhere;
    for (int i = 0;i < PAGE / COCO_PAGE;i++) { cocoMemory.read[to + i] = read + i * COCO_PAGE;cocoMemory.write[to + i] = write + i * COCO_PAGE; }
}

void MEMMap(void) {
    if (coco.model == MODEL_COCO3) { GMEMap();return; }
    const bool has64K = CCOGetModelInfo(coco.model)->ram == 64;
    const bool isAllRAM = (coco.sam & SAM_TY) != 0;
    const int top = (has64K && !isAllRAM && (coco.sam & SAM_P1)) ? 0x8000 : 0;
    cocoMemory.vectors = (cocoMemory.rom[1] != NULL) ? cocoMemory.rom[1] + PAGE - 32 : cocoMemory.nothing;
    for (int i = 0;i < 8;i++) {
        uint8_t *ram = cocoMemory.ram + top * (i < 4) + i * PAGE;
        if (i < 4) MEMSet(i,ram,ram);
        else if (isAllRAM) MEMSet(i,has64K ? ram : NULL,has64K ? ram : NULL);
        else MEMSet(i,(i < 6) ? cocoMemory.rom[i - 4] : cocoMemory.cart[i - 6],NULL);
    }
}

/**
 * @brief      As it is when it is turned on : a pattern of 0 and $FF, as the chips have.
 */
void MEMReset(void) {
    const bool is3 = coco.model == MODEL_COCO3;
    uint8_t *all = is3 ? cocoMemory.all : ram64K;
    const int size = is3 ? COCO3_RAM : COCO_RAM;
    for (int i = 0;i < size;i++) all[i] = (i & 0x80) ? 0xFF : 0;
    cocoMemory.ram = all + size - COCO_RAM;
    VDGSetMemory(cocoMemory.ram,0);
    MEMMap();
}

uint8_t MEMPeek(uint16_t address) {
    if (address >= 0xFFE0) return cocoMemory.vectors[address & 31];
    return cocoMemory.read[address / COCO_PAGE][address & (COCO_PAGE - 1)];
}
void MEMPoke(uint16_t address,uint8_t data) {
    if (coco.model == MODEL_COCO3) cocoMemory.write[address / COCO_PAGE][address & (COCO_PAGE - 1)] = data; else cocoMemory.ram[address] = data;
}
