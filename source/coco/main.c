// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   CoCo and Dragon emulator
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -model <name>       coco2, coco3, dragon32 or dragon64
//          -load <file>        A tape, cartridge or disk (from the PC, not the storage), and start it
//          -tape <path>        A tape on the storage. If it isn't there, it is an empty one
//          -a -b -c -d <path>  A disk on the storage, in drive 0 to 3
//          -cart <path>        A cartridge on the storage
//          -colours <n>        NTSC's false colours : 0 none, 1 or 2 which way round
//          -monitor <name>     A CoCo 3's : tv or rgb
//          -realtape           Tapes at their real speed
//          -realdisk           Disks at their real speed
//          -turbo              The 6809 as fast as it will go
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the RAM when it closes
//          -debug              Start stopped, in the debugger (Scroll Lock)
//          -type <text>        Type this once it has started. \n is ENTER
//

#include "coco.h"
#include "coco_machine.h"
#include "control_module.h"
#include "network_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (500)
#define MOST_LOADED     (4 * 1024 * 1024)

static ROMFILE roms[COCO_ROMS + 1] = {                                              // In COCOROM's order. Which are needed depends on the model
    { "bas12.rom",0x2000,true },{ "extbas11.rom",0x2000,true },{ "dragon_data_ltd_1-0.ic18",0x2000,true },
    { "dragon_data_ltd_1-1.ic17",0x2000,true },{ "mc6847_charset.bin",0x0118,true },
    { "disk11.rom",0x2000,true },{ "ddos10.rom",0x2000,true },
    { "d64_1.rom",0x4000,true },{ "d64_2.rom",0x4000,true },{ "coco3.rom",0x8000,true },{ "gime_charset.bin",0x0280,true },{ NULL }
};

static int speed = -1;
static bool isModelAsked = false;                                                   // With -model
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL;
static const char *typeText = NULL,*loadFile = NULL;
static bool startsDisk = false;
static bool startsTape = false;                                                     // -load had one.

#ifdef CPU_DEBUGGER
static uint8_t *_Pointer(int cpu,uint16_t a) {
    if (a >= 0xFF00 && a < 0xFFE0) return NULL;                                     // The chips
    if (a >= 0xFFE0) return (uint8_t *)&cocoMemory.vectors[a & 31];
    return (uint8_t *)&cocoMemory.read[a / COCO_PAGE][a & (COCO_PAGE - 1)];
}
static uint8_t *_Physical(uint32_t a) { return (a < COCO_RAM) ? &cocoMemory.ram[a] : NULL; }

static void _Describe(int line,char *buffer,int size) {
    const PIA6821SIDE *p = coco.pia[0].side,*q = coco.pia[1].side;
    if (line == 0) snprintf(buffer,size,"SAM %04X  VDG %02X  screen %04X  line %3d",coco.sam,coco.mode,((coco.sam >> 3) & 0x7F) << 9,CCOLine());
    else snprintf(buffer,size,"PIA 0 %02X %02X %02X %02X  PIA 1 %02X %02X %02X %02X",p[0].output,p[0].control,p[1].output,p[1].control,
                  q[0].output,q[0].control,q[1].output,q[1].control);
}
static const DBGMACHINE debugged = { { &cpu6809,NULL },{ "6809",NULL },_Pointer,_Physical,_Describe,CCOExecute,CCOPressReset,CTLUpdate };
#endif

static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (strcmp(option,"-realtape") == 0) TPESetFast(false);
        if (strcmp(option,"-realdisk") == 0) DSKSetFast(false);
        if (strcmp(option,"-turbo") == 0) CCOSetTurbo(true);
        if (value == NULL) continue;
        if (strcmp(option,"-model") == 0) {
            int model = 0;
            while (model < MODELS && strcasecmp(value,CCOGetModelInfo(model)->name) != 0) model++;
            if (model < MODELS) { CCOSetModel(model);isModelAsked = true; } else LOG("There is no %s",value);
        }
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-colours") == 0) VDGSetFalseColours(atoi(value));
        if (strcmp(option,"-monitor") == 0) GMESetRGB(strcmp(value,"rgb") == 0);
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
        if (strcmp(option,"-tape") == 0 && !TPEInsert(value) && !TPENew(value)) LOG("%s can't be used",value);
        if (option[0] == '-' && option[1] >= 'a' && option[1] < 'a' + COCO_DRIVES && option[2] == '\0') {
            if (!DSKInsert(option[1] - 'a',value)) LOG("%s can't be used as a disk",value);
        }
        if (strcmp(option,"-cart") == 0 && !CRTInsert(value)) LOG("%s can't be used",value);
    }
}

/**
 * @brief      -load : a tape or a cartridge, from the PC.
 */
static bool _Load(void) {
    FILE *f = fopen(loadFile,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(MOST_LOADED);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,MOST_LOADED,f);
    if (f != NULL) fclose(f);
    if (size == 0) { free(data);LOG("%s can't be loaded",loadFile);return false; }
    const char *name = strrchr(loadFile,'/'),*type = strrchr(loadFile,'.');
    char where[FS_MAXFILENAMESIZE+1];
    snprintf(where,sizeof(where),"/%s",(name == NULL) ? loadFile : name + 1);
    startsTape = type != NULL && strcasecmp(type,".cas") == 0;
    startsDisk = type != NULL && (strcasecmp(type,".dsk") == 0 || strcasecmp(type,".vdk") == 0 || strcasecmp(type,".dmk") == 0 || strcasecmp(type,".os9") == 0);
    if (startsDisk) {
        const bool isIn = DSKInsertData(0,where,data,size);
        free(data);
        return isIn;
    }
    return startsTape ? TPEInsertData(where,data,size) : CRTInsertData(where,data,size);
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();CCORunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    fwrite(cocoMemory.ram,1,COCO_RAM,f);
    return fclose(f) == 0;
}

/**
 * @brief      Only the ROMs of the model that was chosen have to be there. Without them, use a model that has its own, unless
 *             this one was asked for. If there is none, wait for them.
 */
static bool _CheckROMs(void) {
    if (CCOMissingROMs(CCOGetModel())[0] == '\0') return true;
    for (int i = 0;i < MODELS && !isModelAsked;i++) {
        if (CCOMissingROMs(i)[0] != '\0') continue;
        LOG("There are no ROMs for the %s, so it is the %s",CCOGetModelInfo(CCOGetModel())->title,CCOGetModelInfo(i)->title);
        CCOSetModel(i);
        return true;
    }
    const COCOMODEL *m = CCOGetModelInfo(CCOGetModel());
    roms[m->low].isOptional = roms[m->high].isOptional = false;
    CTLSetWaiting(true);
    if (!ROMLoad("coco",roms,CTLUpdate)) return false;
    CCOSetROMs(roms);
    CTLSetWaiting(false);
    return true;
}

int MAINPROGRAM(void) {
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!CCOInitialise()) { LOG("Not enough memory");return 1; }
    if (!ROMLoad("coco",roms,CTLUpdate)) return 1;
    CCOSetROMs(roms);
    if (AUDInitialise(SNDGetSampleFrequency())) SNDSetSource(AUDFill);
    INPInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetMachine(&debugged);
    #endif
    SETSetVolume(SETGetVolume());
    SETLoad();
    _Options();
    if (!_CheckROMs()) return 1;
    if (loadFile != NULL && !_Load()) return 1;
    if (startsTape) INPStartTape(); else INPRestart();
    if (startsDisk && DSKCommand()[0] != '\0') INPTypeWhenReady(DSKCommand());
    if (typeText != NULL) INPTypeWhenReady(typeText);
    if (speed >= 0) CCOSetSpeed(speed);
    LOG("CoCo started");
    COCOSTATISTICS *s = CCOGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (CCOUpdate()) {
            INPFrame();
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn, %dus out of step",
                    (int)((s->busy - last.busy) * 100 / ((uint64_t)REPORT_FRAMES * CCOFrameTime())),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES,s->outOfStep);
                last = *s;
            }
            if (enough || !CCOIsFlatOut() || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        COMUpdate();
    }
    TPESave();DSKSave();
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
