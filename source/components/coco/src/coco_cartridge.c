// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_cartridge.c
//      Purpose :   Cartridges : a ROM at $C000, which starts itself
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      One of up to 16K is repeated to fill it. A bigger one has banks of 16K, chosen by $FF40.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "coco_machine.h"

#define BANK            (0x4000)
#define MOST            (32 * BANK)

static char where[FS_MAXFILENAMESIZE+1] = "";
static uint8_t *data = NULL;
static int banks = 0;

const char *CRTWhere(void) { return where; }
bool CRTIsIn(void) { return data != NULL; }

void CRTSetBank(uint8_t bank) {
    for (int i = 0;i < 4;i++) cocoMemory.cart[i] = (data != NULL) ? data + ((bank + i / 2) % banks) * BANK + (i & 1) * (BANK / 2) : NULL;
    MEMMap();
}

void CRTSetROM(const uint8_t *rom) {
    CRTSetBank(0);
    if (rom != NULL) { cocoMemory.cart[0] = rom;cocoMemory.cart[1] = cocoMemory.cart[2] = cocoMemory.cart[3] = NULL;MEMMap(); }
}

static void _TakeOut(void) { free(data);data = NULL;banks = 0;where[0] = '\0';CRTSetBank(0); }

bool CRTInsertData(const char *name,uint8_t *new,int size) {
    if ((size & 0xFF) != 0 && size > 0x100) {                                       // (Some have a header, or a byte missing at the end.)
        const int extra = size & 0xFF;
        if (extra < 128) { size -= extra;memmove(new,new + extra,size); }
    }
    banks = (size + BANK - 1) / BANK;
    uint8_t *all = (size < 256 || size > MOST) ? NULL : malloc(banks * BANK);
    if (all == NULL) { free(new);LOG("%s can't be a cartridge",name);return false; }
    int part = 256;
    while (part < size) part *= 2;                                                  // Repeats at the next power of 2
    for (int i = 0;i < banks * BANK;i++) all[i] = (i % part < size) ? new[i % part] : 0xFF;
    free(new);
    const int count = banks;
    _TakeOut();
    data = all;banks = count;
    snprintf(where,sizeof(where),"%s",name);
    CRTSetBank(0);
    return true;
}

bool CRTInsert(const char *name) {
    if (name[0] == '\0') { _TakeOut();return true; }
    const int32_t h = FSOpenMode((char *)name,FSMODE_READ);
    const int32_t size = (h < 0) ? 0 : FSSize(h);
    uint8_t *new = (size > 0 && size <= MOST) ? malloc(size) : NULL;
    const bool isRead = new != NULL && FSRead(h,new,size) == size;
    if (h >= 0) FSClose(h);
    if (!isRead) { free(new);return false; }
    return CRTInsertData(name,new,size);
}
