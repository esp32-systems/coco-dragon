// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, gamepads, and typing by itself
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Esc        Turn it off and on
//

#include <stdlib.h>
#include <string.h>
#include "coco.h"
#include "coco_machine.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"

#define CTRL            (0x11)                                                      // Either
#define SCREEN          (0x0400)
#define COLUMNS         (32)
#define ROWS            (16)
#define READY_AFTER     (10)                                                        // Frames, from when it says OK
#define READY_LATEST    (400)                                                       // Type it by now, whatever it says
#define RUN_AFTER       (45)                                                        // Frames after the motor stops, that it has loaded
#define DEAD            (16)                                                        // A stick this near its middle is there

static volatile bool resetWanted = false,turboWanted = false;
static char *toType = NULL;
static int readyFrames = 0,waitFrames = 0;
static enum { NOTHING,LOADS,LOADED } starting = NOTHING;                            // A BASIC program on a tape needs RUN as well
static int stillFrames = 0;

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown || MENKey(code)) return;
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    readyFrames = waitFrames = 0;
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

void INPRestart(void) { free(toType);toType = NULL;starting = NOTHING;CCOReset(); }

void INPStartTape(void) {
    TPERewind();
    INPRestart();
    if (TPECommand()[0] == '\0') return;                                            // (It has no files that BASIC can load.)
    INPTypeWhenReady(TPECommand());
    if (strstr(TPECommand(),"EXEC") == NULL) { starting = LOADS;stillFrames = 0; }
}

/**
 * @return     How many lines of the screen are only "OK"
 */
static int _CountOK(void) {
    int count = 0;
    for (int i = 0;i < ROWS;i++) {
        const uint8_t *p = cocoMemory.ram + SCREEN + i * COLUMNS;
        if (p[0] == ('O' & 0x3F) + 0x40 && p[1] == ('K' & 0x3F) + 0x40 && p[2] == 0x60) count++;
    }
    return count;
}

void INPFrame(void) {
    if (toType != NULL) {
        if (_CountOK() > 0) readyFrames++;
        if (++waitFrames < READY_LATEST && readyFrames < READY_AFTER) return;
        KEYType(toType);
        free(toType);toType = NULL;
        return;
    }
    if (starting == NOTHING || KEYIsTyping()) return;
    if (TPEIsMoving()) { starting = LOADED;stillFrames = 0;return; }
    if (starting == LOADED && _CountOK() > 0 && ++stillFrames > RUN_AFTER) { starting = NOTHING;KEYType("RUN\n"); }
}

static int _Stick(int8_t value,int16_t pad) {
    if (pad != 0) return (pad < 0) ? 0 : 63;
    return (value > -DEAD && value < DEAD) ? 32 : (value + 128) >> 2;
}

void INPUpdate(void) {
    for (int i = 0;i < 2;i++) {
        const HIDGAMEPAD *p = HIDReadGamepad(i);
        if (p == NULL || !p->connected) KEYSetJoystick(i,32,32,false);
        else KEYSetJoystick(i,_Stick(p->lx,p->dx),_Stick(p->ly,p->dy),p->a || p->b || p->x || p->y);
    }
    if (turboWanted) { turboWanted = false;CCOSetTurbo(!CCOGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
