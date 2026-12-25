// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_machine.c
//      Purpose :   The machine : its models, the PIAs, the SAM, and a frame
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A line is 57 cycles of the slow clock. The 6847's HS is on PIA 0's CA1, and its FS, which is low from the end of the
//      picture until the next frame, on CB1. PIA 0 makes IRQ, and PIA 1 FIRQ.
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "coco_machine.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define PICTURE_LINES   (192)
#define BORDER_LINES    ((COCO_LINES - PICTURE_LINES) / 2)
#define BORDER_WIDTH    ((COCO_WIDTH - 256) / 2)
#define SAM_FAST        (0x1000)                                                    // R1
#define FS_LINES3       (6)
#define ACIA_EMPTY      (0x10)                                                      // It has sent everything.
#define TURBO_MOST      (32)                                                        // Times as fast
#define MIDDLE          (32)                                                        // Of a joystick

static const COCOMODEL models[MODELS] = {
    { "coco2","CoCo 2",64,false,14318180,262,38,ROM_EXTENDED,ROM_BASIC },
    { "dragon32","Dragon 32",32,true,14218000,312,63,ROM_DRAGON_LOW,ROM_DRAGON_HIGH },
    { "dragon64","Dragon 64",64,true,14218000,312,63,ROM_DRAGON64,ROM_DRAGON64 },
    { "coco3","CoCo 3",512,false,14318180,263,38,ROM_COCO3,ROM_COCO3 }
};

COCO coco;
static ROMFILE *roms = NULL;                                                        // Those that main.c has

static int nextModel = MODEL_COCO2,lineNow = 0,owed = 0;
static int64_t slowCycles = 0;
static int rest = 0;                                                                // Of the line, after what CPUExecute() was asked for
static bool turbo = false;
static int turboRate = 1,lineRate = 1;                                              // Times as fast, and CPU cycles in a slow one, in this line
static bool isDrawn = false,isFrameDone = false;
static uint8_t acia[4];                                                             // The Dragon 64's 6551, with nothing connected
static bool isAllNew = false;                                                       // The CPU has forgotten its lines

const COCOMODEL *CCOGetModelInfo(int model) { return &models[model]; }
void CCOSetModel(int model) { if (model >= 0 && model < MODELS) nextModel = model; }
int CCOGetModel(void) { return nextModel; }
int64_t CCOClock(void) { return slowCycles; }
int64_t KEEPINRAM(CCONow)(void) {
    const int left = rest + cpu6809.remaining;
    return slowCycles - ((lineRate == 1) ? left : left / lineRate);
}

/**
 * @brief      Turbo : only the CPU is faster, and it has all the time there is. Not when a tape moves, as the CPU times that.
 */
void CCOSetTurbo(bool on) { turbo = on;turboRate = 1; }
bool CCOGetTurbo(void) { return turbo; }

/**
 * @brief      After a frame : change turbo's speed for what is left of the time.
 *
 * @param[in]  taken  Microseconds that the frame took
 * @param[in]  most   What it can take
 */
void CCOAdjustTurbo(int taken,int most) {
    if (!turbo || taken <= 0) return;
    int better = turboRate * most / taken;
    if (better > turboRate + 1) better = turboRate + 1;                             // Slowly up, but straight down.
    turboRate = (better < 1) ? 1 : (better > TURBO_MOST) ? TURBO_MOST : better;
}

int CCOClockRate(void) { return models[coco.model].crystal / 16; }
int CCOFrameTime(void) { return (int)((int64_t)models[coco.model].lines * COCO_LINE * 1000000 / CCOClockRate()); }
int CCOLine(void) { return lineNow; }

void CCOSetROMs(ROMFILE *files) { roms = files;VDGSetFont(files[ROM_VDG].data);GMESetFont(files[ROM_GIME].data);VDGSetFalseColours(VDGGetFalseColours()); }

/**
 * @brief      Load any that have been put there since. It doesn't wait for them.
 */
static void _LookForROMs(void) {
    static ROMFILE all[COCO_ROMS + 1];
    if (roms == NULL) return;
    for (int i = 0;i < COCO_ROMS;i++) { all[i] = roms[i];all[i].isOptional = true; }
    if (!ROMLoad("coco",all,NULL)) return;
    for (int i = 0;i < COCO_ROMS;i++) roms[i].data = all[i].data;
    CCOSetROMs(roms);
}

const char *CCOMissingROMs(int model) {
    static char text[80];
    text[0] = '\0';
    const COCOROM needed[2] = { models[model].low,models[model].high };
    if (roms[needed[0]].data == NULL || roms[needed[1]].data == NULL) _LookForROMs();// (They may have come since it started.)
    for (int i = 0;i < 2;i++) if (roms[needed[i]].data == NULL && (i == 0 || needed[1] != needed[0])) {
        if (text[0] != '\0') strcat(text,", ");
        strcat(text,roms[needed[i]].name);
    }
    return text;
}

// *******************************************************************************************
//
//                                        The PIAs
//
// *******************************************************************************************

/**
 * @brief      The joystick that CA2 and CB2 choose is higher than what the sound's DAC is making.
 */
static bool _Compare(void) {
    const int which = (coco.pia[0].side[PIA_A].c2 ? 1 : 0) | (coco.pia[0].side[PIA_B].c2 ? 2 : 0);
    return coco.joystick[which] >= (PIAPins(&coco.pia[1],PIA_A) >> 2);
}

static uint8_t _Input(PIA6821STATE *pia,int side) {
    if (pia == &coco.pia[0]) {
        if (side == PIA_B) return 0xFF;
        return (KEYRows(PIAPins(pia,PIA_B)) & ~(coco.buttons & 3)) | (_Compare() ? 0x80 : 0);
    }
    if (side == PIA_A) return TPEIsHigh(CCONow()) ? 0xFF : 0xFE;
    const bool isSenseHigh = models[coco.model].isDragon || (PIAPins(&coco.pia[0],PIA_B) & 0x40);
    return isSenseHigh ? 0xFE : 0xFA;                                               // Bit 2 says how much memory there is. Bit 0, not busy
}

/**
 * @brief      What is heard : the DAC or the tape, as PIA 0's CA2 and CB2 choose, if PIA 1's CB2 is on. And always, the single
 *             bit in PIA 1's port B.
 */
static void _Sound(void) {
    const int which = (coco.pia[0].side[PIA_A].c2 ? 1 : 0) | (coco.pia[0].side[PIA_B].c2 ? 2 : 0);
    const int64_t now = CCONow();
    int level = 0;
    if (coco.pia[1].side[PIA_B].c2 && (coco.pia[1].side[PIA_B].control & 0x20)) {
        if (which == 0) level = (PIAPins(&coco.pia[1],PIA_A) >> 2) * 3;
        if (which == 1 && TPEIsMoving()) level = TPEIsHigh(now) ? 40 : 0;
    }
    if (coco.pia[1].side[PIA_B].direction & coco.pia[1].side[PIA_B].output & 2) level += 63;
    AUDSetLevel(level,now);
}

/**
 * @brief      The ROMs. The Dragon 64 has one for its 32K mode, and one that is copied to the top of memory for 64K, chosen by
 *             PIA 1's PB2, if it is an output.
 */
static void _ChooseROM(void) {
    const COCOMODEL *m = &models[coco.model];
    const PIA6821SIDE *b = &coco.pia[1].side[PIA_B];
    const bool isOther = coco.model == MODEL_DRAGON64 && (b->direction & 4) && !(b->output & 4) && roms[ROM_DRAGON64_RAM].data != NULL;
    const uint8_t *low = roms[isOther ? ROM_DRAGON64_RAM : m->low].data;
    const uint8_t *high = (m->low == m->high && low != NULL) ? low + 0x2000 : roms[m->high].data;
    if (low == cocoMemory.rom[0] && high == cocoMemory.rom[1]) return;
    cocoMemory.rom[0] = low;cocoMemory.rom[1] = high;
    MEMMap();
}

static void _Output(PIA6821STATE *pia,int side,uint8_t pins) {
    if (pia != &coco.pia[1]) return;
    if (side == PIA_B) { coco.mode = pins & 0xF8;if (coco.model == MODEL_DRAGON64) _ChooseROM(); } else TPERecord(pins >> 2,CCONow());
    _Sound();
}

/**
 * @brief      CA2 and CB2 : the tape's motor, and what is heard.
 */
static void _C2(PIA6821STATE *pia,int side,bool level) {
    if (pia == &coco.pia[1] && side == PIA_A) TPESetMotor(level,CCONow());
    _Sound();
}

static bool isPIAOn[2],isGIMEOn[2];                                                 // IRQ, and FIRQ

static void _SetLine(int n) {
    const bool isOn = isPIAOn[n] || isGIMEOn[n];
    if (n == 0) CPUSetIRQ(&cpu6809,isOn); else CPUSetFIRQ(&cpu6809,isOn);
}

static void _Interrupt(PIA6821STATE *pia) {
    const bool isOn = PIAIRQ(pia,PIA_A) || PIAIRQ(pia,PIA_B);
    const int n = pia - coco.pia;
    if (isPIAOn[n] == isOn && !isAllNew) return;                                    // (Setting a line is slow, and HS is every line.)
    isPIAOn[n] = isOn;
    _SetLine(n);
}

void CCOSetGIMELines(bool irq,bool firq) {
    if (isGIMEOn[0] != irq) { isGIMEOn[0] = irq;_SetLine(0); }
    if (isGIMEOn[1] != firq) { isGIMEOn[1] = firq;_SetLine(1); }
}

uint8_t CCOReadChip(uint16_t address) {
    if (coco.model == MODEL_DRAGON64 && address < 0xFF20 && (address & 4)) return ((address & 3) == 1) ? ACIA_EMPTY : ((address & 3) == 0) ? 0 : acia[address & 3];
    if (address < 0xFF40) return PIARead(&coco.pia[(address >> 5) & 1],address & 3);
    if (address < 0xFF60 && DSKIsFitted() && (coco.model != MODEL_COCO3 || GMEIsDiskOn())) return DSKRead(address,CCONow());
    if (coco.model == MODEL_COCO3 && address >= 0xFF90 && address < 0xFFC0) return GMERead(address);
    return (address >= 0xFFE0) ? MEMPeek(address) : 0xFF;
}

/**
 * @brief      The SAM's bits are each two addresses : an even one clears it, an odd one sets it.
 */
void CCOWriteChip(uint16_t address,uint8_t data) {
    if (coco.model == MODEL_DRAGON64 && address < 0xFF20 && (address & 4)) { acia[address & 3] = data;return; }
    if (address < 0xFF40) { PIAWrite(&coco.pia[(address >> 5) & 1],address & 3,data);return; }
    if (address < 0xFF60 && DSKIsFitted() && (coco.model != MODEL_COCO3 || GMEIsDiskOn())) { DSKWrite(address,data,CCONow());return; }
    if (address == 0xFF40) CRTSetBank(data);
    if (coco.model == MODEL_COCO3 && address >= 0xFF90 && address < 0xFFC0) GMEWrite(address,data);
    if (address < 0xFFC0 || address >= 0xFFE0) return;
    const uint16_t bit = 1 << ((address >> 1) & 15),was = coco.sam;
    coco.sam = (address & 1) ? (coco.sam | bit) : (coco.sam & ~bit);
    if ((coco.sam ^ was) & 0xE400) MEMMap();
}

// *******************************************************************************************
//
//                                    Reset, and a frame
//
// *******************************************************************************************

bool CCOInitialise(void) {
    for (int i = 0;i < 2;i++) {
        coco.pia[i].input = _Input;coco.pia[i].output = _Output;coco.pia[i].interrupt = _Interrupt;coco.pia[i].c2Output = _C2;
        for (int side = 0;side < 2;side++) coco.pia[i].side[side].c1 = true;
    }
    memset(coco.joystick,MIDDLE,sizeof(coco.joystick));
    return MEMInitialise() && VIDInitialise();
}

void CCOPressReset(void) {
    coco.sam = 0;
    CCOSetGIMELines(false,false);
    if (coco.model == MODEL_COCO3) GMEReset();
    MEMMap();
    isAllNew = true;PIAReset(&coco.pia[0]);PIAReset(&coco.pia[1]);isAllNew = false;
    CPUReset(&cpu6809);
    owed = 0;
}

void CCOReset(void) {
    coco.model = nextModel;
    _ChooseROM();
    acia[2] = acia[3] = 0;
    memset(&cpu6809,0,sizeof(cpu6809));
    MEMReset();
    DSKReset();
    const uint8_t *dos = DSKIsFitted() ? roms[models[coco.model].isDragon ? ROM_DRAGON_DOS : ROM_DISK].data : NULL;
    CRTSetROM(dos);
    CCOPressReset();
    VIDRedraw();
}

static void KEEPINRAM(_NextLine)(void) {
    lineRate = (coco.sam & SAM_FAST) ? 2 : 1;
    if (turbo && !TPEIsMoving()) lineRate *= turboRate;
    owed += COCO_LINE * lineRate;
    AUDAdvance(slowCycles);
    slowCycles += COCO_LINE;
}

/**
 * @brief      The rest of it, in a CoCo 3. FS is only low for 6 lines.
 */
static void KEEPINRAM(_BeginLine3)(void) {
    static COCOLINE l;
    if (lineNow == 0) PIASetC1(&coco.pia[0],PIA_B,true);
    if (lineNow == models[MODEL_COCO3].lines - FS_LINES3) PIASetC1(&coco.pia[0],PIA_B,false);
    if (CRTIsIn() && !DSKIsFitted()) GMEInterrupt(GIME_CARTRIDGE);
    if (GMEBeginLine(lineNow,isDrawn ? &l : NULL) >= 0 && isDrawn) VIDLine(&l);
    GMEInterrupt(GIME_HORIZONTAL);
    _NextLine();
}

/**
 * @brief      The next line begins : the sync signals, and what the 6847 draws in it.
 */
static void KEEPINRAM(_BeginLine)(void) {
    static COCOLINE l;
    const COCOMODEL *m = &models[coco.model];
    if (++lineNow >= m->lines) { lineNow = 0;isFrameDone = true;KEYUpdate();TPEUpdate();DSKUpdate(); }
    const int first = m->firstLine;
    PIASetC1(&coco.pia[0],PIA_A,false);PIASetC1(&coco.pia[0],PIA_A,true);           // HS
    if (CRTIsIn() && !DSKIsFitted()) { PIASetC1(&coco.pia[1],PIA_B,false);PIASetC1(&coco.pia[1],PIA_B,true); } // A cartridge joins CART to the clock.
    if (coco.model == MODEL_COCO3) { _BeginLine3();return; }
    if (lineNow == 0) PIASetC1(&coco.pia[0],PIA_B,true);                            // FS
    if (lineNow == first) VDGStart();
    if (lineNow == first + PICTURE_LINES) PIASetC1(&coco.pia[0],PIA_B,false);
    const bool isPicture = lineNow >= first && lineNow < first + PICTURE_LINES;
    const int shown = lineNow - (first - BORDER_LINES);
    if (isDrawn && shown >= 0 && shown < COCO_LINES) {
        l.line = shown;
        memset(l.pixels,VDGBorder(),COCO_WIDTH);
        if (isPicture) VDGLine(l.pixels + BORDER_WIDTH);
        VIDLine(&l);
    } else if (isPicture) VDGLine(NULL);
    _NextLine();
}

/**
 * @brief      Run it for some cycles, or until its CPU reaches a breakpoint.
 *
 * @return     How many it ran. It can be a few more.
 */
int KEEPINRAM(CCOExecute)(int cycles) {
    int done = 0;
    while (done < cycles) {
        if (owed <= 0) _BeginLine();
        if (owed <= 0) continue;
        int asked = (owed < cycles - done) ? owed : cycles - done;
        if (DSKIsFitted()) {
            rest = owed;
            const int next = DSKRun(CCONow());
            if (next < asked) asked = next;
        }
        if (coco.model == MODEL_COCO3) {
            rest = owed;
            const int next = GMERun(CCONow());
            if (next < asked) asked = next;
        }
        rest = owed - asked;
        const int ran = CPUExecute(&cpu6809,asked);
        owed -= ran;done += ran;
        rest = owed;cpu6809.remaining = 0;
        if (cpu6809.breakHit) break;
    }
    return done;
}

/**
 * @brief      A frame ends when the first line of the next begins.
 */
void KEEPINRAM(CCORunFrame)(bool draw) {
    const uint64_t before = cpu6809.totalCycles;
    isDrawn = draw;isFrameDone = false;
    while (!isFrameDone) {
        const int left = (models[coco.model].lines - lineNow) * COCO_LINE;          // (Nearly to its end, then line by line.)
        #ifdef CPU_DEBUGGER
        DBGExecute(left);
        if (!COMAppRunning()) break;
        #else
        CCOExecute(left);
        #endif
    }
    CCOGetStatistics()->cycles += cpu6809.totalCycles - before;
}
