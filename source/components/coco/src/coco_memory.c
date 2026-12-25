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
CPU6809STATE cpu6809;

#define CPU_FETCH(cpu,address)      (cocoMemory.read[(address) >> 13][(address) & (PAGE - 1)])
#define CPU_READ(cpu,address)       (((address) >= CHIPS) ? CCOReadChip(address) : CPU_FETCH(cpu,address))
#define CPU_WRITE(cpu,address,data) { if ((address) >= CHIPS) CCOWriteChip(address,data); \
                                      else cocoMemory.write[(address) >> 13][(address) & (PAGE - 1)] = (data); }
#include "cpu_execute.h"

static uint8_t *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    #endif
}

bool MEMInitialise(void) {
    cocoMemory.ram = _Allocate(COCO_RAM);
    cocoMemory.nothing = _Allocate(PAGE);cocoMemory.nowhere = _Allocate(PAGE);
    if (cocoMemory.ram == NULL || cocoMemory.nothing == NULL || cocoMemory.nowhere == NULL) return false;
    memset(cocoMemory.nothing,0xFF,PAGE);
    return true;
}

void MEMMap(void) {
    const bool has64K = CCOGetModelInfo(coco.model)->ram == 64;
    const bool isAllRAM = (coco.sam & SAM_TY) != 0;
    const int top = (has64K && !isAllRAM && (coco.sam & SAM_P1)) ? 0x8000 : 0;
    for (int i = 0;i < 4;i++) cocoMemory.read[i] = cocoMemory.write[i] = cocoMemory.ram + top + i * PAGE;
    for (int i = 4;i < 8;i++) {
        const uint8_t *rom = (i < 6) ? cocoMemory.rom[i - 4] : cocoMemory.cart[i - 6];
        cocoMemory.read[i] = (rom != NULL) ? rom : cocoMemory.nothing;
        cocoMemory.write[i] = cocoMemory.nowhere;
        if (isAllRAM) cocoMemory.read[i] = has64K ? cocoMemory.ram + i * PAGE : cocoMemory.nothing;
        if (isAllRAM && has64K) cocoMemory.write[i] = cocoMemory.ram + i * PAGE;
    }
}

/**
 * @brief      As it is when it is turned on : a pattern of 0 and $FF, as the chips have.
 */
void MEMReset(void) {
    for (int i = 0;i < COCO_RAM;i++) cocoMemory.ram[i] = (i & 0x80) ? 0xFF : 0;
    MEMMap();
}

uint8_t MEMPeek(uint16_t address) {
    if (address >= 0xFFE0) return cocoMemory.rom[1] ? cocoMemory.rom[1][address & (PAGE - 1)] : 0xFF;
    return cocoMemory.read[address >> 13][address & (PAGE - 1)];
}
void MEMPoke(uint16_t address,uint8_t data) { cocoMemory.ram[address] = data; }
