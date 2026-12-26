// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_disk.c
//      Purpose :   Disks : both machines' controllers, and the files
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CoCo's : a WD1773 at $FF48, and a control register at $FF40. With its bit 7 on, the CPU is halted until there is a
//      byte for it. DragonDOS's : a WD2797 at $FF40, and its register at $FF48. Each byte is an FIRQ, by the cartridge's line.
//      In both, the end of a command is an NMI, if bit 5 of the register is on.
//
//      The controller, with its ROM, is there from the next reset if there is a disk in any drive : many programs from tape
//      need the memory that it takes.
//
//      Disks are double density, with 18 sectors of 256 bytes, numbered from 1. The files (.dsk, whatever they are) :
//
//          DMK         A header of 16 bytes, then everything that is on each track, after a table of 128 bytes
//          VDK         "dk", then 10 bytes or more : the Dragon's
//          JVC         Only the sectors. If the size isn't a multiple of 256, what is over is a header : sectors, sides, ...
//

#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "coco_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define SECTOR_SIZE     (256)
#define SECTORS         (18)
#define TRACK_DATA      (SECTORS * SECTOR_SIZE)
#define TRACK_SIZE      (6250)
#define TABLE           (128)                                                       // DMK's, on each track
#define DMK_HEADER      (16)
#define MOST_DATA       (2 * 1024 * 1024)
#define SAVE_FRAMES     (60)
#define MOVING_FRAMES   (12)



#define CONTROL_NMI     (0x20)                                                      // And, on the CoCo, double density
#define COCO_HALT       (0x80)
#define DRAGON_SINGLE   (0x08)

static char where[COCO_DRIVES][FS_MAXFILENAMESIZE+1];
static enum { PLAIN,DMK } kind[COCO_DRIVES];
static int headerSize[COCO_DRIVES];                                                 // In the file, before the tracks
static uint8_t control = 0;
static bool isFitted = false,wasInterrupt = false,wasRequest = false;
static uint32_t usEach = 65536;                                                     // Microseconds in a cycle, x 65536
static char command[32];

const char *DSKWhere(int drive) { return where[drive]; }
bool DSKIsFitted(void) { return isFitted; }
const char *DSKCommand(void) { return command; }

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

// *******************************************************************************************
//
//                                          Tracks
//
// *******************************************************************************************

static uint8_t *_Fill(uint8_t *p,uint8_t d,int count) { memset(p,d,count);return p + count; }

static uint8_t *_EndBlock(const uint8_t *from,uint8_t *p) {                         // Its CRC, from its mark
    uint16_t crc = 0xFFFF;
    for (;from < p;from++) {
        crc ^= *from << 8;
        for (int i = 0;i < 8;i++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    *p++ = crc >> 8;*p++ = crc;
    return p;
}

static void _MakeTrack(uint8_t *to,const uint8_t *sectors,int track,int side) {
    uint8_t *p = _Fill(to,0x4E,32),*from;
    for (int s = 0;s < SECTORS;s++) {
        p = _Fill(p,0,8);from = p;p = _Fill(p,0xA1,3);
        *p++ = 0xFE;*p++ = track;*p++ = side;*p++ = s + 1;*p++ = 1;
        p = _EndBlock(from,p);
        p = _Fill(p,0x4E,22);p = _Fill(p,0,12);from = p;p = _Fill(p,0xA1,3);
        *p++ = 0xFB;memcpy(p,sectors + s * SECTOR_SIZE,SECTOR_SIZE);
        p = _EndBlock(from,p + SECTOR_SIZE);
        p = _Fill(p,0x4E,24);
    }
    _Fill(p,0x4E,to + TRACK_SIZE - p);
}

static void _TakeTrack(uint8_t *sectors,const uint8_t *b,int size) {                // Get the sectors back
    int sector = 0;
    for (int i = 0;i + 7 < size;i++) {
        if (b[i] != 0xA1 || b[i + 1] != 0xA1 || b[i + 2] != 0xA1) continue;
        if (b[i + 3] == 0xFE) { sector = b[i + 6];i += 7; }
        else if ((b[i + 3] == 0xFB || b[i + 3] == 0xF8) && sector >= 1 && sector <= SECTORS && i + 4 + SECTOR_SIZE <= size) {
            memcpy(sectors + (sector - 1) * SECTOR_SIZE,b + i + 4,SECTOR_SIZE);
            i += 3 + SECTOR_SIZE;sector = 0;
        }
    }
}

static void _MakeTable(uint8_t *table,const uint8_t *b,int size) {                  // DMK's : where the IDs are
    int n = 0;
    memset(table,0,TABLE);
    for (int i = 0;i + 3 < size && n < TABLE / 2;i++) if (b[i] == 0xA1 && b[i + 1] == 0xA1 && b[i + 2] == 0xA1 && b[i + 3] == 0xFE) {
        const int at = (i + 3 + TABLE) | 0x8000;
        table[n * 2] = at;table[n * 2 + 1] = at >> 8;
        n++;i += 3;
    }
}

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

static uint8_t *_Track(const FDCDISK *d,int n) {                                    // The nth in the file
    return d->data + ((n % d->sides) * d->tracks + n / d->sides) * d->trackSize;
}

static void _Save(int drive) {
    FDCDISK *d = &coco.fdc.disk[drive];
    if (d->data == NULL) return;
    const int all = d->tracks * d->sides,size = (kind[drive] == DMK) ? d->trackSize + TABLE : TRACK_DATA;
    bool isChanged = false,ok = true;
    for (int i = 0;i < all;i++) isChanged |= d->isChanged[i % d->sides][i / d->sides];
    if (!isChanged) return;
    uint8_t *data = _Allocate(size);
    const int32_t h = (data == NULL) ? -1 : FSOpenMode(where[drive],FSMODE_READ | FSMODE_WRITE);
    for (int i = 0;i < all && h >= 0 && ok;i++) {
        if (!d->isChanged[i % d->sides][i / d->sides]) continue;
        if (kind[drive] == DMK) {
            _MakeTable(data,_Track(d,i),d->trackSize);
            memcpy(data + TABLE,_Track(d,i),d->trackSize);
        } else { memset(data,0,size);_TakeTrack(data,_Track(d,i),d->trackSize); }
        ok = FSSeek(h,headerSize[drive] + i * size) >= 0 && FSWrite(h,data,size) == size;
    }
    if (h >= 0) FSClose(h);
    free(data);
    if (h < 0 || !ok) { LOG("Can't write to %s",where[drive]);d->isProtected = true; }
    memset(d->isChanged,0,sizeof(d->isChanged));
}

/**
 * @brief      What to type to start a disk of Disk BASIC's : it boots, or it has a program.
 */
static void _MakeCommand(const FDCDISK *d) {
    uint8_t *sectors = _Allocate(TRACK_DATA);
    command[0] = '\0';
    if (sectors == NULL || d->tracks < 35) { free(sectors);return; }
    _TakeTrack(sectors,_Track(d,34 * d->sides),d->trackSize);
    if (sectors[0] == 'O' && sectors[1] == 'S') { strcpy(command,"DOS\n");free(sectors);return; }
    memset(sectors,0xFF,TRACK_DATA);
    _TakeTrack(sectors,_Track(d,17 * d->sides),d->trackSize);
    int best = 0;
    for (const uint8_t *e = sectors + 2 * SECTOR_SIZE;e < sectors + 11 * SECTOR_SIZE && e[0] != 0xFF;e += 32) {
        if (e[0] == 0 || !isalnum(e[0])) continue;                                  // Deleted, or a line in the directory
        char name[9];
        memcpy(name,e,8);name[8] = '\0';
        for (int i = 7;i >= 0 && name[i] == ' ';i--) name[i] = '\0';
        const bool isBASIC = e[11] == 0,isProgram = e[11] == 2 && memcmp(e + 8,"BIN",3) == 0;
        const int score = (memcmp(name,"AUTOEXEC",8) == 0) ? 9 : (strstr(name,"BOOT") || strstr(name,"LOAD") || strstr(name,"START") || strstr(name,"MENU")) ? 6 : 3;
        if (isBASIC && score > best) { best = score;snprintf(command,sizeof(command),"RUN\"%s\"\n",name); }
        if (isProgram && best < 2) { best = 2;snprintf(command,sizeof(command),"LOADM\"%s\":EXEC\n",name); }
    }
    free(sectors);
}

const char *DSKNewType(void) { return CCOGetModelInfo(CCOGetModel())->isDragon ? ".vdk" : ".dsk"; }

/**
 * @brief      Make an empty disk's file, as the machine that it is now formats one : a CoCo's, or DragonDOS's.
 */
bool DSKCreate(const char *name) {
    enum { COCO_TRACKS = 35,COCO_DIRECTORY = 17,GRANULES = 68,DRAGON_TRACKS = 40,DRAGON_DIRECTORY = 20,DRAGON_COPY = 16,ENTRIES = 10,ENTRY = 25 };
    static uint8_t track[TRACK_DATA];
    static const uint8_t vdk[12] = { 'd','k',12,0,0x10,0x10,'N',0,DRAGON_TRACKS,1 };
    const bool isDragon = CCOGetModelInfo(CCOGetModel())->isDragon;
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0;
    if (isDragon && ok) ok = FSWrite(h,(uint8_t *)vdk,sizeof(vdk)) == sizeof(vdk);
    for (int t = 0;t < (isDragon ? DRAGON_TRACKS : COCO_TRACKS) && ok;t++) {
        memset(track,isDragon ? 0xE5 : 0xFF,sizeof(track));
        if (!isDragon && t == COCO_DIRECTORY) memset(track + SECTOR_SIZE + GRANULES,0,SECTOR_SIZE - GRANULES); // Sector 2 has what is free.
        if (isDragon && (t == DRAGON_DIRECTORY || t == DRAGON_COPY)) {
            memset(track,0,sizeof(track));
            for (int s = 0;s < DRAGON_TRACKS * SECTORS;s++) {                       // A bit for each sector, 1 if it's free. The first 180 bytes
                const bool isUsed = s / SECTORS == DRAGON_DIRECTORY || s / SECTORS == DRAGON_COPY;
                if (!isUsed) track[s >> 3] |= 1 << (s & 7);
            }
            track[0xFC] = DRAGON_TRACKS;track[0xFD] = SECTORS;track[0xFE] = ~DRAGON_TRACKS;track[0xFF] = ~SECTORS;
            for (int s = 2;s < SECTORS;s++) for (int e = 0;e < ENTRIES;e++) track[s * SECTOR_SIZE + e * ENTRY] = 0x89; // None, and none after
        }
        ok = FSWrite(h,track,TRACK_DATA) == TRACK_DATA;
    }
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    return ok;
}

bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size) {
    FDCDISK *d = &coco.fdc.disk[drive],new = { NULL };
    int header = 0,newKind = PLAIN,perTrack = SECTORS;
    if (name[0] != '\0') {
        const int length = (size > DMK_HEADER) ? data[2] | (data[3] << 8) : 0;
        if (length > TABLE + 1000 && length <= 0x4000 && data[1] > 0 && data[1] <= FDC_MOST_TRACKS &&
            (data[0] == 0 || data[0] == 0xFF) && size % length == DMK_HEADER &&
            size >= DMK_HEADER + (data[1] - 1) * length * ((data[4] & 0x10) ? 1 : 2)) {
            newKind = DMK;header = DMK_HEADER;
            new.tracks = data[1];new.sides = (data[4] & 0x10) ? 1 : 2;new.trackSize = length - TABLE;new.isProtected = data[0] == 0xFF;
        } else {
            if (size > 12 && data[0] == 'd' && data[1] == 'k') { header = data[2] | (data[3] << 8);new.sides = data[9]; }
            else if (size % SECTOR_SIZE != 0) {
                header = size % SECTOR_SIZE;
                perTrack = data[0];new.sides = (header > 1) ? data[1] : 1;
            } else {
                const int tracks = size / TRACK_DATA;                               // OS-9 says in its first sector how many sides.
                new.sides = (tracks > 80 || (tracks > 42 && (data[0x10] & 1))) ? 2 : 1;
            }
            if (perTrack != SECTORS || new.sides < 1 || new.sides > 2 || size - header < SECTOR_SIZE) return false;
            const int count = (size - header + TRACK_DATA * new.sides - 1) / (TRACK_DATA * new.sides);
            new.tracks = (count < 35) ? 35 : count;new.trackSize = TRACK_SIZE;
        }
        if (new.tracks > FDC_MOST_TRACKS || size > MOST_DATA) return false;
        new.data = _Allocate(new.sides * new.tracks * new.trackSize);
        uint8_t *sectors = _Allocate(TRACK_DATA);
        if (new.data == NULL || sectors == NULL) { free(new.data);free(sectors);return false; }
        for (int i = 0;i < new.tracks * new.sides;i++) {
            if (newKind == DMK) {
                const int from = header + i * (new.trackSize + TABLE) + TABLE;              // (Some haven't got the last track.)
                if (from + new.trackSize <= size) memcpy(_Track(&new,i),data + from,new.trackSize);
                continue;
            }
            const int at = header + i * TRACK_DATA,left = (at < size) ? size - at : 0;
            memset(sectors,0xFF,TRACK_DATA);
            memcpy(sectors,data + ((left > 0) ? at : 0),(left > TRACK_DATA) ? TRACK_DATA : left);
            _MakeTrack(_Track(&new,i),sectors,i / new.sides,i % new.sides);
        }
        free(sectors);
    }
    _Save(drive);
    if (FDCIsBusy(&coco.fdc)) FDCReset(&coco.fdc);                                  // (It has a pointer to the old one.)
    free(d->data);
    *d = new;
    kind[drive] = newKind;headerSize[drive] = header;
    snprintf(where[drive],sizeof(where[drive]),"%s",name);
    if (drive == 0) { command[0] = '\0';if (d->data != NULL) _MakeCommand(d); }
    return true;
}

bool DSKInsert(int drive,const char *name) {
    if (name[0] == '\0') return DSKInsertData(drive,"",NULL,0);
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST_DATA) ? _Allocate(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size;
    FSClose(h);
    const bool isIn = ok && DSKInsertData(drive,name,data,size);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) coco.fdc.disk[drive].isProtected = true;
    return isIn;
}

static int quiet = SAVE_FRAMES;                                                     // Frames since a drive did anything
static bool isFast = true;

void DSKSetFast(bool on) { isFast = on; }
bool DSKGetFast(void) { return isFast; }

/**
 * @brief      Is a program using a disk ? It goes on for a little while after, as there are gaps between sectors.
 */
bool DSKIsMoving(void) { return quiet < MOVING_FRAMES; }

void DSKUpdate(void) {
    quiet = (coco.fdc.status & 1) ? 0 : quiet + 1;                                  // (Busy.)
    if (quiet == SAVE_FRAMES) DSKSave();
}
void DSKSave(void) { for (int i = 0;i < COCO_DRIVES;i++) _Save(i); }

// *******************************************************************************************
//
//                                       The controllers
//
// *******************************************************************************************

/**
 * @brief      What the CPU gets from the controller now.
 */
static void KEEPINRAM(_Lines)(void) {
    FDC *f = &coco.fdc;
    if (!CCOGetModelInfo(coco.model)->isDragon) {
        if (f->interrupt) control &= ~COCO_HALT;
        CPUSetHalt(&cpu6809,(control & COCO_HALT) && !f->request);
    } else if (f->request != wasRequest) {
        PIASetC1(&coco.pia[1],PIA_B,f->request);
        wasRequest = f->request;
    }
    const bool isOn = f->interrupt && (control & CONTROL_NMI);
    if (isOn && !wasInterrupt) CPUNMI(&cpu6809);
    wasInterrupt = isOn;
}

static inline int64_t _Time(int64_t cycles) { return (cycles * usEach) >> 16; }

void DSKReset(void) {
    const COCOMODEL *m = CCOGetModelInfo(coco.model);
    DSKSave();
    isFitted = false;
    for (int i = 0;i < COCO_DRIVES;i++) isFitted |= coco.fdc.disk[i].data != NULL;
    coco.fdc.is2797 = m->isDragon;
    FDCReset(&coco.fdc);
    usEach = (uint32_t)(65536.0 * 16000000.0 / m->crystal + 0.5);
    control = 0;wasInterrupt = wasRequest = false;
    CPUSetHalt(&cpu6809,false);
}

/**
 * @brief      Do what it has to by now.
 *
 * @return     Cycles until it next has something to do
 */
int KEEPINRAM(DSKRun)(int64_t now) {
    FDC *f = &coco.fdc;
    if (!FDCIsBusy(f)) return COCO_LINE * 2;
    const int64_t us = _Time(now);
    FDCRun(f,us);
    _Lines();
    const int64_t left = FDCNext(f) - us;
    return (left > 100) ? COCO_LINE * 2 : (int)left * 57 / 64 + 1;
}

uint8_t KEEPINRAM(DSKRead)(uint16_t a,int64_t now) {
    const bool isDragon = coco.fdc.is2797;
    if ((a & 0x1C) != (isDragon ? 0 : 8)) return 0xFF;
    const uint8_t d = FDCRead(&coco.fdc,a & 3,_Time(now));
    _Lines();
    return d;
}

void KEEPINRAM(DSKWrite)(uint16_t a,uint8_t d,int64_t now) {
    FDC *f = &coco.fdc;
    const int part = (a >> 3) & 3;
    if (f->is2797) {
        if (part == 0) FDCWrite(f,a & 3,d,_Time(now));
        else if (part == 1) { FDCRun(f,_Time(now));control = d;f->drive = d & 3;f->isSingle = (d & DRAGON_SINGLE) != 0; }
    } else if (part == 1) FDCWrite(f,a & 3,d,_Time(now));
    else if (part == 0) {
        FDCRun(f,_Time(now));
        control = d;
        f->drive = (d & 4) ? 2 : (d & 2) ? 1 : (d & 1) ? 0 : (d & 0x40) ? 3 : 0;
        f->side = (d & 0x40) && f->drive != 3;f->isSingle = (d & CONTROL_NMI) == 0;
    }
    _Lines();
}
