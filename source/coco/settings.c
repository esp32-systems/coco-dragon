// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      settings.c
//      Purpose :   The settings, and keeping them in a file on the storage.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is coco.cfg : a line for each, its name and value. A line that isn't known, or a value that
//      can't be, is ignored. It is written when the menu closes, if something was changed. The command
//      line's options are used after it is read. (From the BBC emulator's settings.c.)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "input.h"
#include "coco_machine.h"
#include "sound_module.h"
#include "display_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define DIRECTORY       "/"
#define FILE_NAME       "/coco.cfg"
#else
#define DIRECTORY       "/coco"
#define FILE_NAME       "/coco/coco.cfg"                                          // The rest of the card is for other things.
#endif
#define FILE_SIZE       (2048)                                                      // The most that is read
#define USUAL_VOLUME    (70)

static int volume = USUAL_VOLUME;

int SETGetVolume(void) { return volume; }
void SETSetVolume(int percent) { volume = percent;SNDSetVolume(percent); }

static int _GetTurbo(void) { return CCOGetTurbo(); }
static void _SetTurbo(int n) { CCOSetTurbo(n != 0); }
static int _GetFast(void) { return TPEGetFast(); }
static void _SetFast(int n) { TPESetFast(n != 0); }
static int _GetFastDisks(void) { return DSKGetFast(); }
static void _SetFastDisks(int n) { DSKSetFast(n != 0); }
static int _GetRGB(void) { return GMEIsRGB(); }
static void _SetRGB(int n) { GMESetRGB(n != 0); }

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "model",0,MODELS - 1,CCOGetModel,CCOSetModel },                               // In coco_machine.h's order
    { "turbo",0,1,_GetTurbo,_SetTurbo },
    { "fasttapes",0,1,_GetFast,_SetFast },
    { "fastdisks",0,1,_GetFastDisks,_SetFastDisks },
    { "colours",0,2,VDGGetFalseColours,VDGSetFalseColours },
    { "rgb",0,1,_GetRGB,_SetRGB },
    { "volume",0,100,SETGetVolume,SETSetVolume }
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read the settings, if there are any. The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        char *value = strchr(line,' ');
        if (value == NULL) continue;
        *value++ = '\0';
        const int number = atoi(value);
        const int drive = (strncmp(line,"drive",5) == 0) ? line[5] - '0' : -1;
        if ( drive >= 0 && drive < COCO_DRIVES && !DSKInsert(drive,value)) LOG("There is no %s",value);
        if (strcmp(line,"tape") == 0 && !TPEInsert(value)) LOG("There is no %s",value);
        if (strcmp(line,"cartridge") == 0 && !CRTInsert(value)) LOG("There is no %s",value);
        for (int i = 0;i < SETTINGS;i++)
            if (strcmp(line,settings[i].name) == 0 && number >= settings[i].low && number <= settings[i].high) settings[i].set(number);
    }
}

/**
 * @brief      Write the settings.
 *
 * @return     false if they can't be.
 */
bool SETSave(void) {
    char data[FILE_SIZE];
    int size = 0;
    for (int i = 0;i < SETTINGS;i++) size += snprintf(data + size,sizeof(data) - size,"%s %d\n",settings[i].name,settings[i].get());
    for (int i = 0;i < COCO_DRIVES;i++)
        if (DSKWhere(i)[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"drive%d %s\n",i,DSKWhere(i));
    if (TPEWhere()[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"tape %s\n",TPEWhere());
    if (CRTWhere()[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"cartridge %s\n",CRTWhere());
    if (size >= (int)sizeof(data)) return false;
    if (STGIsAvailable()) FSCreateDirectory(DIRECTORY);                             // A new card hasn't got it.
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0) return false;
    bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
