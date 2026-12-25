// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_gime_video.c
//      Purpose :   The CoCo 3's GIME : drawing a line, on core 1
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Two half pixels are one of the 320 that are shown, so its 640 across modes have 640. The narrower ones, which are 512,
//      have a border at each side. The colours are 6 bits : a real one gives them to an RGB monitor as they are, but a
//      television shows quite different ones, so programs ask which there is.
//

#include <string.h>
#include "common_module.h"
#include "coco_machine.h"

#define ROWS            (8)
#define HALVES          (COCO_WIDTH * 2)
#define BORDER          (16)                                                        // In a line's colours

//
//      5 x 8 : accents, then ASCII. They were drawn for this, as the chip's own ROM (gime_charset.bin) isn't here. If the
//      owner has it, it is used.
//
static const uint8_t ourFont[128][ROWS] = {
    {14,17,16,16,17,14,4,8},{10,0,17,17,17,17,15,0},{2,4,14,17,31,16,14,0},{4,10,14,1,15,17,15,0},
    {10,0,14,1,15,17,15,0},{8,4,14,1,15,17,15,0},{4,10,14,1,15,17,15,0},{0,0,15,16,16,16,15,8},
    {4,10,14,17,31,16,14,0},{10,0,14,17,31,16,14,0},{8,4,14,17,31,16,14,0},{10,0,12,4,4,4,14,0},
    {4,10,12,4,4,4,14,0},{12,18,20,18,17,17,22,16},{10,0,4,10,17,31,17,17},{4,10,4,10,17,31,17,17},
    {2,4,14,17,17,17,14,0},{0,0,26,5,15,20,11,0},{15,20,20,30,20,20,23,0},{4,10,14,17,17,17,14,0},
    {10,0,14,17,17,17,14,0},{0,1,14,19,21,25,14,16},{4,10,17,17,17,17,15,0},{8,4,17,17,17,17,15,0},
    {14,19,19,21,25,25,14,0},{10,0,14,17,17,17,17,14},{10,0,17,17,17,17,17,14},{14,16,12,18,12,2,28,0},
    {6,9,8,28,8,9,22,0},{4,4,31,4,4,0,31,0},{12,18,12,0,0,0,0,0},{6,4,4,14,4,4,8,0},
    {0,0,0,0,0,0,0,0},{4,4,4,4,4,0,4,0},{10,10,10,0,0,0,0,0},{10,10,31,10,31,10,10,0},
    {4,15,16,14,1,30,4,0},{25,25,2,4,8,19,19,0},{8,20,20,8,21,18,13,0},{4,4,4,0,0,0,0,0},
    {2,4,8,8,8,4,2,0},{8,4,2,2,2,4,8,0},{0,4,21,14,21,4,0,0},{0,4,4,31,4,4,0,0},
    {0,0,0,12,12,4,8,0},{0,0,0,31,0,0,0,0},{0,0,0,0,0,12,12,0},{1,1,2,4,8,16,16,0},
    {14,17,19,21,25,17,14,0},{4,12,4,4,4,4,14,0},{14,17,1,14,16,16,31,0},{14,17,1,6,1,17,14,0},
    {2,6,10,31,2,2,2,0},{31,16,30,1,1,17,14,0},{14,16,16,30,17,17,14,0},{31,1,2,4,8,16,16,0},
    {14,17,17,14,17,17,14,0},{14,17,17,15,1,1,14,0},{0,12,12,0,12,12,0,0},{12,12,0,12,12,4,8,0},
    {2,4,8,16,8,4,2,0},{0,0,31,0,31,0,0,0},{8,4,2,1,2,4,8,0},{14,17,1,2,4,0,4,0},
    {14,17,1,13,21,21,14,0},{4,10,17,17,31,17,17,0},{30,9,9,14,9,9,30,0},{14,17,16,16,16,17,14,0},
    {30,9,9,9,9,9,30,0},{31,16,16,30,16,16,31,0},{31,16,16,30,16,16,16,0},{15,16,16,19,17,17,15,0},
    {17,17,17,31,17,17,17,0},{14,4,4,4,4,4,14,0},{1,1,1,1,17,17,14,0},{17,18,20,24,20,18,17,0},
    {16,16,16,16,16,16,31,0},{17,27,21,21,17,17,17,0},{17,25,21,19,17,17,17,0},{14,17,17,17,17,17,14,0},
    {30,17,17,30,16,16,16,0},{14,17,17,17,21,18,13,0},{30,17,17,30,20,18,17,0},{14,17,8,4,2,17,14,0},
    {31,4,4,4,4,4,4,0},{17,17,17,17,17,17,14,0},{17,17,17,10,10,4,4,0},{17,17,17,21,21,27,17,0},
    {17,17,10,4,10,17,17,0},{17,17,10,4,4,4,4,0},{31,1,2,4,8,16,31,0},{14,8,8,8,8,8,14,0},
    {16,16,8,4,2,1,1,0},{14,2,2,2,2,2,14,0},{4,10,17,0,0,0,0,0},{0,0,0,0,0,0,0,31},
    {8,4,2,0,0,0,0,0},{0,0,14,1,15,17,15,0},{16,16,30,17,17,17,30,0},{0,0,15,16,16,16,15,0},
    {1,1,15,17,17,17,15,0},{0,0,14,17,31,16,14,0},{6,9,8,28,8,8,8,0},{0,0,15,17,17,15,1,14},
    {16,16,30,17,17,17,17,0},{4,0,12,4,4,4,14,0},{2,0,6,2,2,2,18,12},{16,16,18,20,24,20,18,0},
    {12,4,4,4,4,4,14,0},{0,0,26,21,21,21,21,0},{0,0,30,17,17,17,17,0},{0,0,14,17,17,17,14,0},
    {0,0,30,17,17,30,16,16},{0,0,15,17,17,15,1,1},{0,0,22,25,16,16,16,0},{0,0,15,16,14,1,30,0},
    {8,8,28,8,8,9,6,0},{0,0,17,17,17,17,15,0},{0,0,17,17,17,10,4,0},{0,0,17,21,21,21,10,0},
    {0,0,17,10,4,10,17,0},{0,0,17,17,17,15,1,14},{0,0,31,2,4,8,31,0},{2,4,4,8,4,4,2,0},
    {4,4,4,0,4,4,4,0},{8,4,4,2,4,4,8,0},{9,22,0,0,0,0,0,0},{0,0,0,0,0,0,0,31},
};
static uint8_t font[128][ROWS];

//
//      What a television shows, from MAME's gime.cpp
//
static const uint32_t television[64] = {
    0x000000,0x004c00,0x004300,0x0a3100,0x2f1b00,0x550100,0x6c0000,0x770006,0x71004b,0x5c008b,0x3b00b8,0x1100ca,0x001499,0x002c62,0x004011,0x004b00,
    0x2d2d2d,0x069800,0x288f00,0x537d00,0x786700,0xa04c00,0xb63402,0xc3224c,0xbd1693,0xa814d5,0x881cfe,0x5e2cff,0x105ee9,0x0076b2,0x008b60,0x009618,
    0x747474,0x41d714,0x62cf00,0x8ebd00,0xb4a700,0xdd8c01,0xf5733a,0xfe6085,0xfd53ce,0xe950ff,0xc958ff,0x9e67ff,0x4e9aff,0x36b3f7,0x26c9a3,0x2bd558,
    0xfdfdfe,0x88e85a,0xa1e03f,0xbed238,0xd8c342,0xf1b161,0xfea08d,0xfe95bf,0xfd8ef1,0xef8eff,0xd895ff,0xb9a1ff,0x86c4ff,0x78d4f2,0x71e2b6,0xffffff
};

const uint8_t gimeLegacy[VDG_COLOURS] = { 0,1,2,3,4,5,6,7,8,12,14,15,10,11,13,8,9,10,11,BORDER };

/**
 * @brief      Use the chip's own characters. Each two have 80 bits : 5 columns of 16, wired in this odd order.
 */
void GMESetFont(const uint8_t *rom) {
    static const uint8_t order[ROWS][2] = { { 0,4 },{ 15,11 },{ 1,2 },{ 14,13 },{ 6,3 },{ 9,12 },{ 7,5 },{ 8,10 } };
    for (int c = 0;c < 128;c++) for (int r = 0;r < ROWS;r++) {
        uint8_t bits = 0;
        for (int x = 0;x < 5 && rom != NULL;x++) {
            const int at = (c / 2) * 80 + x * 16 + ((x & 1) ? 15 - order[r][c & 1] : order[r][c & 1]);
            bits = (bits << 1) | ((rom[at / 8] >> (7 - at % 8)) & 1);
        }
        font[c][r] = ((rom != NULL) ? bits : ourFont[c][r]) << 2;
    }
}
const uint8_t *GMEFont(int c) { return font[c]; }

static uint32_t _Colour(uint8_t c,bool isRGB,bool isGrey) {
    if (!isRGB && isGrey) {                                                         // Its colour signal is off.
        const uint32_t t = television[c];
        return (((t >> 16) * 77 + ((t >> 8) & 0xFF) * 151 + (t & 0xFF) * 28) >> 8) * 0x010101;
    }
    if (!isRGB) return television[c];
    return (((c >> 4) & 2) | ((c >> 2) & 1)) * 0x550000 | (((c >> 3) & 2) | ((c >> 1) & 1)) * 0x005500 | (((c >> 2) & 2) | (c & 1)) * 0x000055;
}

void GMEColours(const COCOLINE *l,uint32_t *colours) {
    for (int i = 0;i < 16;i++) colours[i] = _Colour(l->palette[i],l->isRGB,l->isGrey);
    colours[BORDER] = _Colour(l->border,l->isRGB,l->isGrey);
}

static void KEEPINRAM(_Text)(const COCOLINE *l,uint8_t *to,int each) {
    static const uint8_t underlines[8] = { 255,255,255,7,8,8,9,255 };
    const bool hasAttributes = (l->resolution & 1) != 0,isUnderline = l->row == underlines[l->mode & 7];
    for (int i = 0;i < l->bytes;i += hasAttributes ? 2 : 1) {
        const uint8_t a = hasAttributes ? l->pixels[i + 1] : 0;
        uint8_t bits = (l->row < ROWS) ? font[l->pixels[i] & 0x7F][l->row] : 0;
        if ((a & 0x40) && isUnderline) bits = 0xFF;
        if ((a & 0x80) && l->isBlinking) bits = 0;
        const uint8_t off = a & 7,on = hasAttributes ? 8 + ((a >> 3) & 7) : 1;
        for (int b = 0x80;b != 0;b >>= 1) for (int n = 0;n < each;n++) *to++ = (bits & b) ? on : off;
    }
}

/**
 * @return     true if it is 640 across. Otherwise 320
 */
bool KEEPINRAM(GMEDecode)(const COCOLINE *l,uint8_t *pixels) {
    const bool isWide = (l->resolution & 4) != 0;
    const int width = isWide ? HALVES : 512;
    if (!(l->mode & 0x80)) {
        const bool isFine = (l->resolution & 0x10) != 0;
        const int all = isFine ? HALVES : HALVES / 2,used = isFine ? width : width / 2;
        if (!isWide) memset(pixels,BORDER,all);
        _Text(l,pixels + (all - used) / 2,1);
        return isFine;
    }
    int bits = 1 << (l->resolution & 3);
    if (bits == 8) bits = 4;
    while (l->bytes * 8 / bits > width) bits *= 2;                                  // (Not that many)
    const int count = 8 / bits,mask = (1 << bits) - 1;
    const int halves = width / (l->bytes * count);                                  // In a pixel
    const bool isFine = halves == 1;
    const int all = isFine ? HALVES : HALVES / 2,used = isFine ? width : width / 2,each = isFine ? 1 : halves / 2;
    if (!isWide) memset(pixels,BORDER,all);
    uint8_t *to = pixels + (all - used) / 2;
    for (int i = 0;i < l->bytes;i++) for (int s = 8 - bits;s >= 0;s -= bits) {
        const uint8_t c = (l->pixels[i] >> s) & mask;
        for (int n = 0;n < each;n++) *to++ = c;
    }
    return isFine;
}
