// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_run.c
//      Purpose :   Running the CoCo in real time, or faster.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include "storage_module.h"
#include "common_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "coco_machine.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define TURBO_PERCENT   (95)                                                        // Of a frame, for turbo. The rest is USB and so on
#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define LATE_US         (40000)                                                     // and when late, this often

static int wanted = 1;
static bool paused = false,drawNext = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t startTime = 0;                                                      // The next is due at the start,
static int64_t startClock = 0;                                                      // and as long after as the CoCo's clock is after this
static COCOSTATISTICS statistics;

/**
 * @brief      Keep in step with the display, if its frames are as long as the CoCo's (or nearly) : each is begun a
 *             little before the display gets to it. Drawing is quicker than that is shown, and later than the one
 *             before, so a picture is never seen half drawn.
 */
#define BEFORE_US       (1800)                                                      // Before the display's sync
#define NEARLY_US       (100)                                                       // How different they can be
#define NUDGE_US        (100)                                                       // The most a frame is moved

static void _KeepInStep(uint64_t due,uint32_t frameTime) {
    uint64_t sync;
    uint32_t period;
    statistics.outOfStep = -1;
    if (wanted != 1 || !DSPGetSync(&sync,&period) || abs((int)period - (int)frameTime) > NEARLY_US) return;
    int late = (int)((int64_t)(due - sync) % (int)period) + BEFORE_US;              // How long after the ideal time
    late %= (int)period;
    if (late > (int)period / 2) late -= period;
    if (late < -(int)period / 2) late += period;
    statistics.outOfStep = abs(late);
    int move = -late / 8;
    if (move > NUDGE_US) move = NUDGE_US;
    if (move < -NUDGE_US) move = -NUDGE_US;
    if (move == 0) move = -late;
    startTime += move;
}

static void _StartAgain(void) { startTime = COMClockMicroseconds();startClock = CCOClock(); }

void CCOSetSpeed(int times) {
    wanted = (times < 0) ? 0 : (times > COCO_MAX_SPEED) ? COCO_MAX_SPEED : times;
    _StartAgain();
}
int CCOGetSpeed(void) { return wanted; }
bool CCOIsFlatOut(void) { return wanted == 0 || (TPEIsMoving() && TPEGetFast()) || (DSKIsMoving() && DSKGetFast()); }

void CCOPause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool CCOIsPaused(void) { return paused; }
void CCORunFrames(uint32_t frames) { CCOPause(true);framesLeft = frames; }
uint32_t CCOFramesLeft(void) { return framesLeft; }
void CCODrawNextFrame(void) { drawNext = true;VIDRedraw(); }
COCOSTATISTICS *KEEPINRAM(CCOGetStatistics)(void) { return &statistics; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool CCOUpdate(void) {
    static uint64_t lastDrawn = 0;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    const uint32_t frameTime = CCOFrameTime();
    bool draw = true;
    const int speed = CCOIsFlatOut() ? 0 : wanted;                 // (Tapes and disks are slow.)
    static int was = 1;
    if (speed != was) { was = speed;_StartAgain(); }
    if (speed != 0) {
        uint64_t due = startTime + (CCOClock() - startClock) * 1000000 / CCOClockRate() / speed;
        if (now < due) return false;
        if (now - due > frameTime * 10) { _StartAgain();due = now; }                // Far too late : start again from here.
        _KeepInStep(due,frameTime);
        draw = now - due < frameTime || now - lastDrawn >= LATE_US;
    }
    if (speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (!VIDReady()) draw = false;                                                  // The machine never waits for the picture.
    if (drawNext) { drawNext = false;draw = true; }
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen.
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) VIDRedraw();
    wasShowing = isShowing;
    #endif
    if (draw) { lastDrawn = now;statistics.drawn++; }
    CCORunFrame(draw);
    if (TPEIsMoving() || FDCIsBusy(&coco.fdc)) STGLoading();                        // Flash the LED
    VIDFrame();
    statistics.frames++;
    const int taken = COMClockMicroseconds() - now;
    statistics.busy += taken;
    if (speed != 0) CCOAdjustTurbo(taken,(int)frameTime / speed * TURBO_PERCENT / 100);
    if (framesLeft != 0) framesLeft--;
    return true;
}
