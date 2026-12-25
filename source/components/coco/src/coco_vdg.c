// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_vdg.c
//      Purpose :   The 6847 : text, semigraphics, and all its graphics modes
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It makes a line at a time. The SAM gives it the addresses : it is told separately how many bytes a line has, and
//      how many times to show each row, so programs that tell them different things get mixed modes (semigraphics 24).
//
//      The pins : bit 7 graphics, 4-6 GM0-2 (or, in text, 4 is semigraphics 6), 3 the other colours.
//

#include <string.h>
#include "common_module.h"
#include "coco_machine.h"

#define GRAPHICS        (0x80)
#define OTHER_COLOURS   (0x08)
#define SEMIGRAPHICS6   (0x10)
#define ROWS            (12)                                                        // Lines in a character
#define FONT_FIRST      (3)                                                         // The first with something in it
#define FONT_ROWS       (7)

//
//      The characters, 5 x 7, in the chip's order : @ A-Z [ \ ] up left, then space to ?. These were drawn for this, as the
//      chip's own ROM isn't here. If the owner has it (mc6847_charset.bin), that is used.
//
static const uint8_t ourFont[64][FONT_ROWS] = {
    {14,17,1,13,21,21,14},{4,10,17,17,31,17,17},{30,9,9,14,9,9,30},{14,17,16,16,16,17,14},{30,9,9,9,9,9,30},{31,16,16,30,16,16,31},
    {31,16,16,30,16,16,16},{15,16,16,19,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{1,1,1,1,17,17,14},{17,18,20,24,20,18,17},
    {16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},
    {30,17,17,30,20,18,17},{14,17,8,4,2,17,14},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,10,10,4,4},{17,17,17,21,21,27,17},
    {17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{14,8,8,8,8,8,14},{16,16,8,4,2,1,1},{14,2,2,2,2,2,14},
    {4,14,21,4,4,4,4},{0,4,8,31,8,4,0},
    {0,0,0,0,0,0,0},{4,4,4,4,4,0,4},{10,10,10,0,0,0,0},{10,10,31,10,31,10,10},{4,15,16,14,1,30,4},{25,25,2,4,8,19,19},
    {8,20,20,8,21,18,13},{4,4,4,0,0,0,0},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,4,21,14,21,4,0},{0,4,4,31,4,4,0},
    {0,0,0,12,12,4,8},{0,0,0,31,0,0,0},{0,0,0,0,0,12,12},{1,1,2,4,8,16,16},{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
    {14,17,1,14,16,16,31},{14,17,1,6,1,17,14},{2,6,10,31,2,2,2},{31,16,30,1,1,17,14},{14,16,16,30,17,17,14},{31,1,2,4,8,16,16},
    {14,17,17,14,17,17,14},{14,17,17,15,1,1,14},{0,12,12,0,12,12,0},{12,12,0,12,12,4,8},{2,4,8,16,8,4,2},{0,0,31,0,31,0,0},
    {8,4,2,1,2,4,8},{14,17,1,2,4,0,4}
};

static uint8_t font[64][ROWS];
static const uint8_t *memory;                                                       // 64K,
static uint16_t start;                                                              // and what is added to the SAM's address
static uint16_t address;                                                            // The row's, from the SAM
static int repeats,row;                                                             // Times that it has been shown, and the line of a character

/**
 * @brief      Use the chip's own characters. It has a bit of 64 characters in each 8 bytes, a column at a time from the right.
 */
void VDGSetFont(const uint8_t *rom) {
    memset(font,0,sizeof(font));
    for (int c = 0;c < 64;c++) for (int r = 0;r < FONT_ROWS;r++) {
        uint8_t bits = 0;
        for (int x = 0;x < 5 && rom != NULL;x++)
            if (rom[(4 - x) * FONT_ROWS * 8 + r * 8 + (c >> 3)] & (0x80 >> (c & 7))) bits |= 0x10 >> x;
        font[c][FONT_FIRST + r] = ((rom != NULL) ? bits : ourFont[c][r]) << 1;
    }
}

void VDGSetMemory(const uint8_t *ram,uint16_t from) { memory = ram;start = from; }
void VDGStart(void) { address = start + (((coco.sam >> 3) & 0x7F) << 9);repeats = row = 0; }

uint8_t VDGBorder(void) {
    if (!(coco.mode & GRAPHICS)) return VDG_BLACK;
    return (coco.mode & OTHER_COLOURS) ? VDG_BUFF : VDG_GREEN;
}

//
//      Four pixels at a time : each bit of a nibble, as a byte of a word (the first pixel is the lowest).
//
static const uint32_t masks[16] = {
    0x00000000,0xFF000000,0x00FF0000,0xFFFF0000,0x0000FF00,0xFF00FF00,0x00FFFF00,0xFFFFFF00,
    0x000000FF,0xFF0000FF,0x00FF00FF,0xFFFF00FF,0x0000FFFF,0xFF00FFFF,0x00FFFFFF,0xFFFFFFFF
};
#define FOUR(c)         ((c) * 0x01010101u)
#define NIBBLE(n,on,off) ((off) ^ (masks[n] & ((on) ^ (off))))

//
//      On an NTSC television two pixels are one cycle of the colour, so in the mode with 256, in white, one alone is blue or
//      red, by whether it is odd. Which is which changes each time that a real one is turned on, and many games ask.
//      For each four pixels, with the ones each side : the four colours.
//
static uint32_t falseColours[64];
static int whichWay = 1;

void VDGSetFalseColours(int which) {
    whichWay = which;
    for (int n = 0;n < 64;n++) {
        uint8_t to[4];
        for (int x = 0;x < 4;x++) {
            const int left = (n >> (5 - x)) & 1,here = (n >> (4 - x)) & 1,right = (n >> (3 - x)) & 1;
            const int odd = (here ? x : x + 1) & 1;
            const bool isWhite = here && (left || right),isBlack = !here && !(left && right);
            to[x] = isWhite ? VDG_OTHER_ON : isBlack ? VDG_OTHER_OFF : (odd == (which == 1)) ? VDG_FALSE_BLUE : VDG_FALSE_RED;
        }
        memcpy(&falseColours[n],to,4);
    }
}
int VDGGetFalseColours(void) { return whichWay; }

static void KEEPINRAM(_FalseLine)(uint32_t *to,int bytes) {
    uint32_t bits = 0;                                                              // The last pixel, then these 8, then the next byte
    uint8_t d = memory[address];
    for (int i = 1;i <= bytes;i++) {
        const uint8_t next = (i < bytes) ? memory[(uint16_t)(address + i)] : 0;
        bits = (bits << 8) | d;
        const uint32_t all = (bits << 1) | (next >> 7);                             // Bit 9 is the last, 8-1 these, and 0 the next.
        *to++ = falseColours[(all >> 4) & 63];*to++ = falseColours[all & 63];
        d = next;
    }
}

/**
 * @brief      A CoCo 3 has lower case instead of semigraphics 6, and its characters are higher up.
 */
static inline uint8_t _CoCo3Text(uint8_t d,bool isLower) {
    const bool isInverse = !(d & 0x40) && !(isLower && d < 0x20);
    const int c = (d & 0x3F) + ((d & 0x20) ? 0 : (isLower && d < 0x20) ? 0x60 : 0x40);
    const uint8_t bits = (row >= 1 && row <= 8) ? GMEFont(c)[row - 1] : 0;
    return isInverse ? bits : bits ^ 0xFF;
}

static void KEEPINRAM(_Text)(uint32_t *to,const uint8_t *from,int count) {
    const bool isOther = (coco.mode & OTHER_COLOURS) != 0,is3 = coco.model == MODEL_COCO3;
    const bool isSix = (coco.mode & SEMIGRAPHICS6) != 0 && !is3,isLower = is3 && (coco.mode & SEMIGRAPHICS6);
    const uint32_t textOn = FOUR(isOther ? VDG_TEXT_ORANGE : VDG_TEXT_GREEN),textOff = FOUR(isOther ? VDG_DARK_ORANGE : VDG_DARK_GREEN);
    const int shift = isSix ? (2 - row / 4) * 2 : (row < 6) ? 2 : 0;
    for (int i = 0;i < count;i++,to += 2) {
        const uint8_t d = from[i];
        if (d & 0x80) {                                                             // Blocks : 2 x 2, or 2 x 3
            const uint32_t on = FOUR(isSix ? (isOther ? VDG_BUFF : VDG_GREEN) + ((d >> 6) & 3) : (d >> 4) & 7),off = FOUR(VDG_BLACK);
            to[0] = ((d >> shift) & 2) ? on : off;to[1] = ((d >> shift) & 1) ? on : off;
        } else {
            const uint8_t bits = is3 ? _CoCo3Text(d,isLower) : font[d & 0x3F][row] ^ ((d & 0x40) ? 0xFF : 0);
            to[0] = NIBBLE(bits >> 4,textOn,textOff);to[1] = NIBBLE(bits & 15,textOn,textOff);
        }
    }
}

/**
 * @brief      The next line. The SAM's V bits say how many bytes a row has, and how many lines.
 */
void KEEPINRAM(VDGLine)(uint8_t *to) {
    static const uint8_t samBytes[8] = { 32,16,32,16,32,16,32,32 },samLines[8] = { 12,3,3,2,2,1,1,1 };
    const int v = coco.sam & 7,mode = (coco.mode >> 4) & 7;
    if (to != NULL) {
        if (!(coco.mode & GRAPHICS)) {
            const int first = (address > 0xFFE0) ? 0x10000 - address : 32;          // (It can go round.)
            _Text((uint32_t *)to,memory + address,first);
            if (first < 32) _Text((uint32_t *)to + first * 2,memory,32 - first);
        } else {
            const bool isTwo = (mode & 1) != 0,isOther = (coco.mode & OTHER_COLOURS) != 0;
            const int bytes = (mode == 0 || (isTwo && mode != 7)) ? 16 : 32;
            const int width = (isTwo ? 1 : 2) * (32 / bytes);                       // Of a pixel
            const uint8_t base = isOther ? VDG_BUFF : VDG_GREEN;
            const uint32_t on = FOUR(isOther ? VDG_OTHER_ON : VDG_TWO_ON),off = FOUR(isOther ? VDG_OTHER_OFF : VDG_TWO_OFF);
            uint32_t *out = (uint32_t *)to;
            if (mode == 7 && isOther && whichWay != 0 && !CCOGetModelInfo(coco.model)->isDragon && !(coco.model == MODEL_COCO3 && GMEIsRGB())) { _FalseLine(out,32);goto done; }
            for (int i = 0;i < bytes;i++) {
                const uint8_t d = memory[(uint16_t)(address + i)];
                if (isTwo && width == 1) {
                    out[0] = NIBBLE(d >> 4,on,off);out[1] = NIBBLE(d & 15,on,off);out += 2;
                } else if (isTwo) {                                                 // Each bit twice
                    for (int s = 6;s >= 0;s -= 2) { const int two = (d >> s) & 3;*out++ = NIBBLE((two & 2) * 6 | (two & 1) * 3,on,off); }
                } else if (width == 4) {
                    for (int s = 6;s >= 0;s -= 2) *out++ = FOUR(base + ((d >> s) & 3));
                } else {
                    for (int s = 4;s >= 0;s -= 4) *out++ = (base + ((d >> (s + 2)) & 3)) * 0x0101u | (base + ((d >> s) & 3)) * 0x01010000u;
                }
            }
        }
    }
done:
    if (++repeats >= samLines[v]) { repeats = 0;address += samBytes[v]; }
    if (++row == ROWS) row = 0;
}
