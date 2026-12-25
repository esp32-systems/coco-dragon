// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_machine.h
//      Purpose :   The CoCo 2 and the Dragon 32
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "cpu_module.h"
#include "pia6821_module.h"
#include "wd1793_module.h"
#include "roms_module.h"

#define COCO_RAM        (0x10000)
#define COCO_MAX_SPEED  (16)
#define COCO_LINE       (57)                                                        // Cycles of the slow clock
#define COCO_WIDTH      (320)                                                       // What is shown : 256 x 192, and some of the border
#define COCO_LINES      (240)
#define COCO_DRIVES     (4)
#define COCO_KEYS       (56)
#define COCO_SHIFT      (55)                                                        // A key : its column (PB) + 8 x its row (PA), as the CoCo has them

//      The ROMs, in the order that CCOSetROMs() has them
typedef enum { ROM_BASIC,ROM_EXTENDED,ROM_DRAGON_LOW,ROM_DRAGON_HIGH,ROM_VDG,ROM_DISK,ROM_DRAGON_DOS,ROM_DRAGON64,ROM_DRAGON64_RAM,COCO_ROMS } COCOROM;

enum { MODEL_COCO2,MODEL_DRAGON32,MODEL_DRAGON64,MODELS };

typedef struct {
    const char *name;
    int ram;                                                                        // K
    bool isDragon;                                                                  // Its keyboard is wired differently, and it is 50Hz
    int crystal;                                                                    // Hz. The slow clock is a 16th of it
    int lines,firstLine;                                                            // In a frame, and the picture's first
    COCOROM low,high;                                                               // 8K at $8000, and at $A000. If they are the same, it is 16K
} COCOMODEL;

typedef struct {
    uint8_t *ram;
    const uint8_t *read[8];                                                         // 8K each, but for the top page
    uint8_t *write[8];
    const uint8_t *rom[2],*cart[2];                                                 // 8K each. The cartridge's are at $C000 and $E000
    uint8_t *nothing,*nowhere;                                                      // Reads as $FF ; writes are lost
} COCOMEMORY;

typedef struct {
    int model;
    uint16_t sam;                                                                   // Its 16 bits : V0-2 F0-6 P1 R0-1 M0-1 TY
    PIA6821STATE pia[2];
    FDC fdc;
    uint8_t mode;                                                                   // PIA 1's port B : the VDG's pins
    uint8_t joystick[4];                                                            // 0-63 : right across, down, left across, down
    uint8_t buttons;                                                                // 1 right, 2 left
} COCO;

extern COCO coco;
extern COCOMEMORY cocoMemory;
extern CPU6809STATE cpu6809;

typedef struct { uint32_t line;uint8_t pixels[COCO_WIDTH]; } COCOLINE;               // (The pixels are written in words.)

typedef struct {
    uint64_t cycles,busy;                                                           // CPU cycles, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} COCOSTATISTICS;

//      coco_machine.c
bool CCOInitialise(void);                                                           // false if there isn't enough memory
void CCOSetROMs(const ROMFILE *roms);                                               // In COCOROM's order, before CCOReset()
const COCOMODEL *CCOGetModelInfo(int model);
const char *CCOMissingROMs(int model);                                              // The files that it can't start without, or ""
void CCOReset(void);                                                                // Turn it off, and on
void CCOPressReset(void);                                                           // The button
void CCOSetModel(int model);                                                        // From the next reset
int CCOGetModel(void);
void CCORunFrame(bool draw);
int CCOExecute(int cycles);                                                         // Less than a frame, for the debugger
int64_t CCOClock(void);                                                             // Slow cycles since the start, at the end of this line,
int64_t CCONow(void);                                                               // and now, for a chip that the CPU is using
int CCOClockRate(void);                                                             // and how many are in a second
int CCOFrameTime(void);                                                             // Microseconds
int CCOLine(void);
uint8_t CCOReadChip(uint16_t address);                                              // $FF00-$FFFF, for the CPU
void CCOWriteChip(uint16_t address,uint8_t data);
//      coco_memory.c
bool MEMInitialise(void);
void MEMReset(void);
void MEMMap(void);                                                                  // After the SAM's bits have changed
uint8_t MEMPeek(uint16_t address);                                                  // As the CPU sees it, but not the chips
void MEMPoke(uint16_t address,uint8_t data);                                        // RAM, whatever is over it
//      coco_vdg.c
enum { VDG_GREEN,VDG_YELLOW,VDG_BLUE,VDG_RED,VDG_BUFF,VDG_CYAN,VDG_MAGENTA,VDG_ORANGE,VDG_BLACK,VDG_DARK_GREEN,VDG_DARK_ORANGE,VDG_TEXT_ORANGE,VDG_FALSE_BLUE,VDG_FALSE_RED,VDG_COLOURS };
void VDGSetFont(const uint8_t *rom);                                                // The chip's own (280 bytes), or NULL for ours
void VDGStart(void);                                                                // The first line of the picture is next
void VDGLine(uint8_t *pixels);                                                      // 256 of them, on a word, or NULL to only count
uint8_t VDGBorder(void);
void VDGSetFalseColours(int which);                                                 // 0 none, 1 or 2 which way round
int VDGGetFalseColours(void);
//      coco_sound.c
bool AUDInitialise(int sampleRate);
void AUDSetLevel(int level,int64_t now);                                            // 0-255, from now
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
//      coco_tape.c
bool TPEInsert(const char *name);                                                   // A .cas file on the storage, or "" for none
bool TPEInsertData(const char *name,uint8_t *data,int size);                        // Or one that has been read (freed here)
bool TPENew(const char *name);                                                      // An empty one. The file is made when something is recorded
const char *TPEWhere(void);
int TPEPercent(void);
void TPERewind(void);
const char *TPECommand(void);                                                       // What to type to load what is on it
void TPESetMotor(bool on,int64_t now);
bool TPEIsMoving(void);
bool TPEIsHigh(int64_t now);                                                        // The signal
void TPERecord(int level,int64_t now);                                              // The DAC has changed : 0-63
void TPEUpdate(void);                                                               // Each frame
void TPESave(void);                                                                 // What was recorded
void TPESetFast(bool on);                                                           // Flat out while the motor is on
bool TPEGetFast(void);
//      coco_disk.c
bool DSKInsert(int drive,const char *name);                                         // A .dsk file on the storage, or "" for none
bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size);        // Or one that has been read
const char *DSKWhere(int drive);
const char *DSKCommand(void);                                                       // What to type to start the one in drive 0, or ""
bool DSKIsFitted(void);                                                             // There is a controller, since the last reset
void DSKReset(void);
void DSKSave(void);                                                                 // What was written
void DSKUpdate(void);                                                               // Each frame : saves it, when it is quiet
int DSKRun(int64_t now);                                                            // Cycles until it next has something to do
uint8_t DSKRead(uint16_t address,int64_t now);                                      // $FF40-$FF5F
void DSKWrite(uint16_t address,uint8_t data,int64_t now);
//      coco_cartridge.c
bool CRTInsert(const char *name);                                                   // On the storage, or "" for none. It is there from the next reset
bool CRTInsertData(const char *name,uint8_t *data,int size);                        // Or one that has been read (freed here)
const char *CRTWhere(void);
void CRTSetBank(uint8_t bank);                                                      // $FF40, for those over 16K
void CRTSetROM(const uint8_t *rom);                                                 // The disk controller's 8K, instead of a cartridge, or NULL
bool CRTIsIn(void);
//      coco_run.c
bool CCOUpdate(void);                                                               // Run a frame, if it is time for one
void CCOSetSpeed(int times);                                                        // 0 is flat out
int CCOGetSpeed(void);
bool CCOIsFlatOut(void);                                                            // It is, or a tape is loading
void CCOPause(bool on);
bool CCOIsPaused(void);
void CCORunFrames(uint32_t frames);                                                 // Then pause
uint32_t CCOFramesLeft(void);
void CCODrawNextFrame(void);
COCOSTATISTICS *CCOGetStatistics(void);
//      coco_video.c
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has all been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
void VIDLine(const COCOLINE *l);
//      coco_keyboard.c
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
enum { JOY_LEFT = 1,JOY_RIGHT = 2,JOY_UP = 4,JOY_DOWN = 8,JOY_BUTTON = 16 };
void KEYSetJoystick(int n,int across,int down,bool button);                         // From a gamepad : 0 the right one, 1 the left. 0-63
void KEYHoldJoystick(int n,uint8_t bits);                                           // From control.py : JOY_xxx
uint8_t KEYRows(uint8_t columns);                                                   // Port A's low 7 bits, for what port B has low
