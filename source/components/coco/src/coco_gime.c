// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_gime.c
//      Purpose :   The CoCo 3's GIME : memory, interrupts, the timer, and which bytes each line shows
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Memory is 64 blocks of 8K. Its map has two sets of 8, chosen by $FF91. Without the map, they are the top 8 blocks, so
//      it is a CoCo 2 with 64K. Blocks $3C-$3F are the ROMs, unless the SAM's TY says that everything is RAM. $FE00-$FEFF can
//      be kept in block $3F, for interrupts.
//
//      With $FF90's bit 7 on, the picture is the 6847's (coco_vdg.c), with colours from the palette.
//
//      The facts are from MAME's gime.cpp (Nathan Woods, Sean Riddle, John Kowalski).
//

#include <string.h>
#include "common_module.h"
#include "coco_machine.h"

#define BLOCK           (0x2000)
#define SAM_TY          (0x8000)
#define SAM_FAST        (0x1000)
#define TOP_64K         (COCO3_RAM - COCO_RAM)
#define FIRST_SHOWN     (14)                                                        // The first line that is on the display
#define QUARTERS        (4)                                                         // The timer's fast clock, in a slow cycle
#define TIMER_EXTRA     (2)                                                         // The 1986 GIME counts two more than it is told
#define LEAST_CYCLES    (8)                                                         // Look at the timer no oftener than this
#define NEVER           (INT64_MAX / 2)

enum { INIT0,INIT1,ENABLE_IRQ,ENABLE_FIRQ,TIMER_HIGH,TIMER_LOW,MODE = 8,RESOLUTION,BORDER,BANK,SCROLL,START_HIGH,START_LOW,ACROSS };
enum { COCO_COMPATIBLE = 0x80,HAS_MAP = 0x40,HAS_IRQ = 0x20,HAS_FIRQ = 0x10,KEEP_FE = 8,HAS_DISK = 4 };

static struct {
    uint8_t reg[16],map[16],palette[16];
    uint8_t irq,firq;                                                               // Waiting
    int64_t timerAt;int timerPeriod;                                                // In quarters of a slow cycle
    bool isBlinking,isLegacy,isBody,wasBody;
    int position,row,bodyLeft;                                                      // Of the picture
} g;
static bool isRGB = false;

void GMESetRGB(bool on) { isRGB = on;VIDRedraw(); }
bool GMEIsRGB(void) { return isRGB; }
bool GMEIsDiskOn(void) { return (g.reg[INIT0] & HAS_DISK) != 0; }

// *******************************************************************************************
//
//                                          Memory
//
// *******************************************************************************************

static const uint8_t *_ROM(int page,int block) {
    const uint8_t mode = g.reg[INIT0] & 3;
    if (mode == 3 || (mode < 2 && block >= 0x3E)) return cocoMemory.cart[(page & 3) ^ 2];
    return (cocoMemory.rom[0] == NULL) ? NULL : cocoMemory.rom[0] + (page & 3) * BLOCK;
}

static void KEEPINRAM(_MapPage)(int page) {
    const int block = (g.reg[INIT0] & HAS_MAP) ? g.map[page + ((g.reg[INIT1] & 1) ? 8 : 0)] & 0x3F : 56 + page;
    uint8_t *ram = cocoMemory.all + block * BLOCK;
    if (block >= 0x3C && !(coco.sam & SAM_TY)) MEMSet(page,_ROM(page,block),NULL); else MEMSet(page,ram,ram);
    if (page == 7 && (g.reg[INIT0] & KEEP_FE)) cocoMemory.read[COCO_PAGES - 1] = cocoMemory.write[COCO_PAGES - 1] = cocoMemory.all + COCO3_RAM - COCO_PAGE;
}

void KEEPINRAM(GMEMap)(void) {
    cocoMemory.vectors = (cocoMemory.rom[0] != NULL) ? cocoMemory.rom[0] + 4 * BLOCK - 32 : cocoMemory.nothing;
    for (int i = 0;i < 8;i++) _MapPage(i);
}

// *******************************************************************************************
//
//                                  Interrupts, and the timer
//
// *******************************************************************************************

static void _Lines(void) { CCOSetGIMELines(g.irq != 0 && (g.reg[INIT0] & HAS_IRQ),g.firq != 0 && (g.reg[INIT0] & HAS_FIRQ)); }

void KEEPINRAM(GMEInterrupt)(uint8_t which) {
    const uint8_t irq = g.irq | (g.reg[ENABLE_IRQ] & which),firq = g.firq | (g.reg[ENABLE_FIRQ] & which);
    if (irq == g.irq && firq == g.firq) return;
    g.irq = irq;g.firq = firq;
    _Lines();
}

static void _StartTimer(int64_t now) {
    const int count = ((g.reg[TIMER_HIGH] & 15) << 8) | g.reg[TIMER_LOW];
    g.timerPeriod = (count + TIMER_EXTRA) * ((g.reg[INIT1] & 0x20) ? 1 : COCO_LINE * QUARTERS);
    g.timerAt = (count == 0) ? NEVER : now * QUARTERS + g.timerPeriod;
}

int KEEPINRAM(GMERun)(int64_t now) {
    const int64_t quarters = now * QUARTERS;
    if (quarters >= g.timerAt) {
        g.timerAt += g.timerPeriod;
        if (g.timerAt <= quarters) g.timerAt = quarters + g.timerPeriod;            // (Shorter than it is looked at)
        g.isBlinking = !g.isBlinking;
        GMEInterrupt(GIME_TIMER);
    }
    if (!((g.reg[ENABLE_IRQ] | g.reg[ENABLE_FIRQ]) & GIME_TIMER)) return COCO_LINE * 2;
    const int64_t left = (g.timerAt - quarters) / ((coco.sam & SAM_FAST) ? QUARTERS / 2 : QUARTERS) + 1;
    return (left < LEAST_CYCLES) ? LEAST_CYCLES : (left > COCO_LINE * 2) ? COCO_LINE * 2 : (int)left;
}

// *******************************************************************************************
//
//                                         Registers
//
// *******************************************************************************************

void GMEReset(void) {
    memset(&g,0,sizeof(g));
    for (int i = 0;i < 16;i++) g.map[i] = 56 + (i & 7);
    g.timerAt = NEVER;
    g.isLegacy = true;
}

/**
 * @brief      What isn't connected reads as the last byte on the bus : the CPU has just read that of the next instruction.
 *             Tetris needs it, to find out that this is a CoCo 3.
 */
uint8_t GMERead(uint16_t address) {
    const uint8_t bus = MEMPeek(cpu6809.pc);
    const int r = address & 15;
    if (address >= 0xFFB0) return g.palette[r] | (bus & 0xC0);
    if (address >= 0xFFA0) return g.map[r] | (bus & 0xC0);
    uint8_t d = bus;
    if (r == ENABLE_IRQ) { d = g.irq;g.irq = 0;_Lines(); }
    if (r == ENABLE_FIRQ) { d = g.firq;g.firq = 0;_Lines(); }
    return d;
}

void GMEWrite(uint16_t address,uint8_t data) {
    const int r = address & 15;
    if (address >= 0xFFB0) { g.palette[r] = data & 0x3F;return; }
    if (address >= 0xFFA0) {
        g.map[r] = data & 0x3F;
        if ((g.reg[INIT0] & HAS_MAP) && (r >> 3) == (g.reg[INIT1] & 1)) _MapPage(r & 7);
        return;
    }
    const uint8_t changed = g.reg[r] ^ data;
    g.reg[r] = data;
    switch(r) {
        case INIT0:         if (changed & 0x4B) GMEMap();
                            _Lines();break;
        case INIT1:         if (changed & 1) GMEMap();
                            if (changed & 0x20) _StartTimer(CCONow());
                            break;
        case ENABLE_IRQ:    g.irq &= data;_Lines();break;                           // Turning one off forgets it.
        case ENABLE_FIRQ:   g.firq &= data;_Lines();break;
        case TIMER_HIGH:    _StartTimer(CCONow());break;
    }
    if ((r == ENABLE_IRQ || r == ENABLE_FIRQ) && (changed & GIME_TIMER) && g.timerAt == NEVER) GMEInterrupt(GIME_TIMER);
}

// *******************************************************************************************
//
//                                        The picture
//
// *******************************************************************************************

static void _BeginPicture(void) {
    g.isLegacy = (g.reg[INIT0] & COCO_COMPATIBLE) != 0;
    const int low = g.reg[START_LOW] << 3,high = g.reg[START_HIGH] << 11;
    g.row = g.isLegacy ? 0 : g.reg[SCROLL] & 15;
    g.position = high + low;
    if (!g.isLegacy) return;
    const int from = (high & 0x70000) | (low & 0x1FF);
    VDGSetMemory(cocoMemory.all + (from & 0x70000),from & 0xFFFF);
    VDGStart();
}

static int KEEPINRAM(_RowLines)(void) {
    static const uint8_t lines[8] = { 1,1,2,8,9,10,11,255 };
    return lines[g.reg[MODE] & 7];
}

/**
 * @brief      A line of one of its own modes : the bytes, for core 1 to draw.
 */
static void KEEPINRAM(_OwnLine)(COCOLINE *l) {
    static const uint8_t graphicsBytes[8] = { 16,20,32,40,64,80,128,160 },textBytes[4] = { 32,40,64,80 };
    const uint8_t mode = g.reg[MODE],resolution = g.reg[RESOLUTION];
    const bool isGraphics = (mode & 0x80) != 0;
    const int bytes = isGraphics ? graphicsBytes[(resolution >> 2) & 7] : textBytes[((resolution >> 2) & 1) | ((resolution >> 3) & 2)] << (resolution & 1);
    const int lines = _RowLines(),across = (g.reg[ACROSS] & 0x7F) * 2;
    if (g.row >= lines) g.row = 0;
    if (l != NULL) {
        l->kind = LINE_GIME;l->mode = mode;l->resolution = resolution;l->row = g.row;l->bytes = bytes;
        const int from = g.position & (COCO3_RAM - 1);
        if (across + bytes <= 256 && from + 256 <= COCO3_RAM) memcpy(l->pixels,cocoMemory.all + from + across,bytes);
        else for (int i = 0;i < bytes;i++) l->pixels[i] = cocoMemory.all[(from + ((across + i) & 0xFF)) & (COCO3_RAM - 1)];
    }
    if (++g.row >= lines) { g.row = 0;g.position += (g.reg[ACROSS] & 0x80) ? 256 : bytes; }
}

int KEEPINRAM(GMEBeginLine)(int line,COCOLINE *l) {
    static const uint8_t first[4] = { 38,36,21,21 },count[4] = { 192,200,225,225 };
    const int size = (g.reg[RESOLUTION] >> 5) & 3,shown = line - FIRST_SHOWN;
    if (line == 0) g.wasBody = g.isBody = false;
    if (!g.wasBody && line >= first[size]) { g.isBody = g.wasBody = true;g.bodyLeft = count[size];_BeginPicture(); }
    if (g.isBody && g.bodyLeft-- <= 0) { g.isBody = false;GMEInterrupt(GIME_VERTICAL); }
    COCOLINE *to = (shown >= 0 && shown < COCO_LINES) ? l : NULL;
    if (to != NULL) {
        to->line = shown;to->isRGB = isRGB;to->isGrey = (g.reg[MODE] & 0x10) != 0;to->isBlinking = g.isBlinking;
        to->mode = to->resolution = to->row = to->bytes = 0;
        memcpy(to->palette,g.palette,16);
        to->border = g.isLegacy ? (!(coco.mode & 0x80) ? 0 : (coco.mode & 8) ? 0x3F : 0x12) : g.reg[BORDER] & 0x3F;
        if (g.isLegacy || !g.isBody) { to->kind = LINE_LEGACY;memset(to->pixels,VDG_BORDER,COCO_WIDTH); }
    }
    if (g.isBody && g.isLegacy) VDGLine((to != NULL) ? to->pixels + (COCO_WIDTH - 256) / 2 : NULL);
    else if (g.isBody) _OwnLine(to);
    return (to != NULL) ? shown : -1;
}
