// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_video.c
//      Purpose :   The CoCo's picture, on the display.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues each line that the 6847 has drawn, as a byte for each pixel. Core 1 makes them the
//      display's. The PC does it at once. A line the same as it was in the last frame isn't drawn.
//
//      It is 320 x 240, shown 3 x 3, so 960 x 720 of the display's 1280 x 720.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "coco_machine.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define SHOWN           (COCO_WIDTH)
#define SCALE           (3)
#define WIDTH           (SHOWN * SCALE)
#define LEFT            ((DSP_WIDTH - WIDTH) / 2 * DSP_BYTES_PER_PIXEL)
#define TOP             ((DSP_HEIGHT - COCO_LINES * SCALE) / 2)

static volatile bool redraw = true;                                                 // The next frame, all of it
static struct { uint32_t a,b; } seen[COCO_LINES];                                   // The last frame's : checksums

#define TURN(x,n)       (((x) << (n)) | ((x) >> (32 - (n))))                        // A multiply only changes the bits above it

//
//      From MAME's mc6847.cpp : measured, in VDG_xxx's order
//
static const uint32_t vdgColours[VDG_COLOURS] = {
    0x30D200,0xC1E500,0x4C3AB4,0x9A3236,0xBFC8AD,0x41AF71,0xC84EF0,0xD47F00,0x263016,0x007C00,0x6B2700,0xFFB700,
    0x267CAD,0xBF7C16,0x30D200,0x263016,0x30D200,0x263016,0xBFC8AD,0x000000
};

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

/**
 * @brief      A CoCo 3's 640 across : two are three pixels, the middle one between them.
 */
static void KEEPINRAM(_Halves)(uint32_t *to,const uint8_t *p,const uint32_t *colours) {
    for (int x = 0;x < SHOWN * 2;x += 8,p += 8,to += 9) {
        uint32_t c[12];
        for (int i = 0;i < 4;i++) {
            const uint32_t a = colours[p[i * 2]],b = colours[p[i * 2 + 1]];
            c[i * 3] = a;c[i * 3 + 1] = ((a & 0xFEFEFE) + (b & 0xFEFEFE)) >> 1;c[i * 3 + 2] = b;
        }
        for (int i = 0;i < 3;i++) {
            const uint32_t *d = c + i * 4;
            to[i * 3] = d[0] | (d[1] << 24);to[i * 3 + 1] = (d[1] >> 8) | (d[2] << 16);to[i * 3 + 2] = (d[2] >> 16) | (d[3] << 8);
        }
    }
}

/**
 * @brief      Is it to be drawn ? Not if it is what is there already. It is known by a checksum, in memory on the chip : on the
 *             board, copying the line to the queue takes longer than making that.
 */
static bool KEEPINRAM(_IsWanted)(const COCOLINE *l) {
    static bool all = false;
    if (l->line == 0) { all = redraw;redraw = false; }
    uint32_t a = 0,b = 1;
    const uint32_t *p = (const uint32_t *)l;
    _Static_assert(sizeof(*l) % 4 == 0,"They are words");
    for (int i = 0;i < (int)sizeof(*l) / 4;i++) { a = TURN(a ^ p[i],13) * 0x9E3779B1u;b = TURN(b ^ p[i],17) * 0x85EBCA6Bu; }
    if (!all && seen[l->line].a == a && seen[l->line].b == b) return false;
    seen[l->line].a = a;seen[l->line].b = b;
    return true;
}

/**
 * @brief      Draw a line.
 */
static void KEEPINRAM(_Do)(const COCOLINE *l) {
    uint8_t *buffer = DSPRowBuffer();
    uint32_t *to = (uint32_t *)(buffer + LEFT);
    const uint8_t *p = l->pixels;
    const uint32_t *colours = vdgColours;
    static uint8_t decoded[COCO_WIDTH * 2];
    static uint32_t ours[VDG_COLOURS];
    if (l->kind != LINE_VDG) {                                                      // A CoCo 3
        uint32_t palette[17];
        GMEColours(l,palette);
        if (l->kind == LINE_LEGACY) {
            for (int i = 0;i < VDG_COLOURS;i++) ours[i] = palette[gimeLegacy[i]];
            ours[VDG_FALSE_BLUE] = vdgColours[VDG_FALSE_BLUE];ours[VDG_FALSE_RED] = vdgColours[VDG_FALSE_RED];
        } else {
            memcpy(ours,palette,sizeof(palette));p = decoded;
            if (GMEDecode(l,decoded)) {
                _Halves(to,decoded,ours);
                DSPRowOutput(buffer,LEFT,WIDTH * DSP_BYTES_PER_PIXEL,TOP + l->line * SCALE,SCALE);
                return;
            }
        }
        colours = ours;
    }
    for (int x = 0;x < SHOWN;x += 4,p += 4,to += 9) {
        const uint32_t a = colours[p[0]],b = colours[p[1]],c = colours[p[2]],d = colours[p[3]];
        to[0] = a | (a << 24);to[1] = (a >> 8) | (a << 16);to[2] = (a >> 16) | (b << 8);
        to[3] = b | (b << 24);to[4] = (b >> 8) | (c << 16);to[5] = (c >> 16) | (c << 8);
        to[6] = c | (d << 24);to[7] = (d >> 8) | (d << 16);to[8] = (d >> 16) | (d << 8);
    }
    DSPRowOutput(buffer,LEFT,WIDTH * DSP_BYTES_PER_PIXEL,TOP + l->line * SCALE,SCALE);
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
void VIDLine(const COCOLINE *l) { if (_IsWanted(l)) _Do(l); }
void VIDFrame(void) { }
bool VIDReady(void) { return true; }
void VIDFlush(void) { }

#else

#define JOBS            (256)                                                       // More than a frame, and a power of 2
#define MOST_LEFT       (64)                                                        // Of the last frame, for another to be drawn
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static COCOLINE *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

void KEEPINRAM(VIDLine)(const COCOLINE *l) {
    if (!_IsWanted(l)) return;
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    jobs[added % JOBS] = *l;
    SET(added,added + 1);
    if (added - GET(taken) >= WAKE_AT) _Wake();
}

void KEEPINRAM(VIDFrame)(void) { if (GET(taken) != added) _Wake(); }
bool KEEPINRAM(VIDReady)(void) { return added - GET(taken) < MOST_LEFT; }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (GET(taken) != added) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(COCOLINE),false);
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

bool VIDInitialise(void) {
    return _QueueInitialise();
}


void VIDRedraw(void) { redraw = true; }
