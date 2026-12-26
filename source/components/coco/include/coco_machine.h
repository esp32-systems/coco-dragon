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
#define COCO3_RAM       (0x80000)
#define COCO_MAX_SPEED  (16)
#define COCO_LINE       (57)                                                        // Cycles of the slow clock
#define COCO_WIDTH      (320)                                                       // What is shown : 256 x 192, and some of the border
#define COCO_LINES      (240)
#define COCO_DRIVES     (4)
#define COCO_KEYS       (56)
#define COCO_SHIFT      (55)                                                        // A key : its column (PB) + 8 x its row (PA), as the CoCo has them

//      The ROMs, in the order that CCOSetROMs() has them
typedef enum { ROM_BASIC,ROM_EXTENDED,ROM_DRAGON_LOW,ROM_DRAGON_HIGH,ROM_VDG,ROM_DISK,ROM_DRAGON_DOS,ROM_DRAGON64,ROM_DRAGON64_RAM,ROM_COCO3,ROM_GIME,COCO_ROMS } COCOROM;

enum { MODEL_COCO2,MODEL_DRAGON32,MODEL_DRAGON64,MODEL_COCO3,MODELS };

typedef struct {
    const char *name,*title;                                                        // For options, and to be read
    int ram;                                                                        // K
    bool isDragon;                                                                  // Its keyboard is wired differently, and it is 50Hz
    int crystal;                                                                    // Hz. The slow clock is a 16th of it
    int lines,firstLine;                                                            // In a frame, and the picture's first
    COCOROM low,high;                                                               // 8K at $8000, and at $A000. If they are the same, it is 16K
} COCOMODEL;

#define COCO_PAGE       (0x200)                                                     // A CoCo 3 has $FE00-$FEFF on its own.
#define COCO_PAGES      (0x10000 / COCO_PAGE)

typedef struct {
    uint8_t *ram;                                                                   // 64K. In a CoCo 3, the top of its 512K
    const uint8_t *read[COCO_PAGES];                                                // Of COCO_PAGE bytes. (The top half of the last is the chips.)
    uint8_t *write[COCO_PAGES];
    const uint8_t *vectors;                                                         // $FFE0-$FFFF, which are always from a ROM
    uint8_t *all;                                                                   // A CoCo 3's 512K
    const uint8_t *rom[2],*cart[4];                                                 // 8K each. The cartridge's are at $C000 and $E000, and a CoCo 3's $8000 and $A000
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

typedef enum { LINE_VDG,LINE_LEGACY,LINE_GIME } LINEKIND;                            // Pixels are VDG_xxx ; the same, by the GIME's palette ; its own modes

typedef struct {                                                                    // A line to be drawn
    uint32_t line;
    uint8_t kind,mode,resolution,row;                                               // LINE_GIME's $FF98 and $FF99, and the line of a character
    uint8_t border,isBlinking,bytes,isRGB,isGrey;
    uint8_t palette[16];
    uint8_t pixels[COCO_WIDTH];                                                     // (Written in words.) For LINE_GIME, the bytes
} COCOLINE;

typedef struct {
    uint64_t cycles,busy;                                                           // CPU cycles, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} COCOSTATISTICS;

//      coco_machine.c
bool CCOInitialise(void);                                                           // false if there isn't enough memory
void CCOSetROMs(ROMFILE *roms);                                                     // In COCOROM's order, before CCOReset()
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
void CCOSetTurbo(bool on);                                                          // The 6809 has all the time there is
bool CCOGetTurbo(void);
void CCOAdjustTurbo(int taken,int most);                                            // After a frame, microseconds
void CCOSetGIMELines(bool irq,bool firq);
//      coco_memory.c
bool MEMInitialise(void);
void MEMReset(void);
void MEMMap(void);                                                                  // After the SAM's bits, or a ROM, have changed
void MEMSet(int page,const uint8_t *read,uint8_t *write);                           // 8K. NULL is nothing
uint8_t MEMPeek(uint16_t address);                                                  // As the CPU sees it, but not the chips
void MEMPoke(uint16_t address,uint8_t data);                                        // RAM, whatever is over it
//      coco_vdg.c
enum { VDG_GREEN,VDG_YELLOW,VDG_BLUE,VDG_RED,VDG_BUFF,VDG_CYAN,VDG_MAGENTA,VDG_ORANGE,VDG_BLACK,VDG_DARK_GREEN,VDG_DARK_ORANGE,VDG_TEXT_ORANGE,VDG_FALSE_BLUE,VDG_FALSE_RED,
       VDG_TEXT_GREEN,VDG_TWO_OFF,VDG_TWO_ON,VDG_OTHER_OFF,VDG_OTHER_ON,VDG_BORDER,VDG_COLOURS }; // (The same colours, but a CoCo 3 can change them alone.)
void VDGSetFont(const uint8_t *rom);                                                // The chip's own (280 bytes), or NULL for ours
void VDGSetMemory(const uint8_t *ram,uint16_t from);                                // 64K, and where the SAM's address is in it
void VDGStart(void);                                                                // The first line of the picture is next
void VDGLine(uint8_t *pixels);                                                      // 256 of them, on a word, or NULL to only count
uint8_t VDGBorder(void);
void VDGSetFalseColours(int which);                                                 // 0 none, 1 or 2 which way round
int VDGGetFalseColours(void);
//      coco_gime.c
enum { GIME_CARTRIDGE = 1,GIME_KEYBOARD = 2,GIME_VERTICAL = 8,GIME_HORIZONTAL = 16,GIME_TIMER = 32 };
void GMEReset(void);
void GMEMap(void);
uint8_t GMERead(uint16_t address);                                                  // $FF90-$FFBF
void GMEWrite(uint16_t address,uint8_t data);
bool GMEIsDiskOn(void);                                                             // $FF40-$FF5F are the cartridge's
void GMEInterrupt(uint8_t which);
int GMERun(int64_t now);                                                            // The timer. Cycles until it next has something to do
int GMEBeginLine(int line,COCOLINE *l);                                             // Make a line, if l isn't NULL. Which line of the display, or -1
void GMESetRGB(bool isRGB);                                                         // An RGB monitor, instead of a television
bool GMEIsRGB(void);
//      coco_gime_video.c (core 1)
void GMESetFont(const uint8_t *rom);                                                // The chip's own (640 bytes), or NULL for ours
const uint8_t *GMEFont(int c);                                                      // 8 rows
void GMEColours(const COCOLINE *l,uint32_t *colours);                               // 17 of them, the last the border
bool GMEDecode(const COCOLINE *l,uint8_t *pixels);                                  // false : 320 of them. true : 640
extern const uint8_t gimeLegacy[];                                                  // Which of the palette each VDG_xxx is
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
const char *DSKNewType(void);                                                       // ".dsk", or ".vdk" for a Dragon
bool DSKCreate(const char *name);                                                   // Make an empty one's file
const char *DSKWhere(int drive);
const char *DSKCommand(void);                                                       // What to type to start the one in drive 0, or ""
bool DSKIsFitted(void);                                                             // There is a controller, since the last reset
void DSKReset(void);
void DSKSave(void);                                                                 // What was written
void DSKUpdate(void);
void DSKSetFast(bool on);                                                           // Flat out while a disk is used
bool DSKGetFast(void);
bool DSKIsMoving(void);                                                               // Each frame : saves it, when it is quiet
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
void VIDFrame(void);                                                                // One has ended
//      coco_keyboard.c
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
enum { JOY_LEFT = 1,JOY_RIGHT = 2,JOY_UP = 4,JOY_DOWN = 8,JOY_BUTTON = 16 };
void KEYSetJoystick(int n,int across,int down,bool button);                         // From a gamepad : 0 the right one, 1 the left. 0-63
void KEYHoldJoystick(int n,uint8_t bits);                                           // From control.py : JOY_xxx
uint8_t KEYRows(uint8_t columns);                                                   // Port A's low 7 bits, for what port B has low
