// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      coco_keyboard.c
//      Purpose :   The keyboard : 7 rows of 8, and typing by itself
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The joysticks are here too.
//
//      Characters are where the PC's keyboard has them, but for those over the digits, which are the CoCo's.
//
//      Gamepads are the joysticks, the first the right one. So is the number pad, with 0 for its button.
//
//      A CoCo 3 also has ALT, CTRL, F1 and F2.
//
//          Esc BREAK       Home CLEAR      Backspace, and the arrows, are the arrows       [ is @
//

#include <string.h>
#include "common_module.h"
#include "coco_machine.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define QUIET           (30)                                                        // Frames
#define S               (0x40)                                                      // With SHIFT
#define SAME            (0xFF)                                                      // Shifted, it is the same key with SHIFT

enum { K_AT = 0,K_UP = 27,K_DOWN,K_LEFT,K_RIGHT,K_SPACE,K_0,K_8 = 40,K_9,K_COLON,K_SEMICOLON,K_COMMA,K_MINUS,K_DOT,K_SLASH,
       K_ENTER,K_CLEAR,K_BREAK,K_ALT,K_CTRL,K_F1,K_F2 };                             // (The last four are a CoCo 3's.)

static const struct { uint8_t key,code,shifted; } keyMap[] = {
    { KEY_ENTER,K_ENTER,SAME },{ KEY_KPENTER,K_ENTER,SAME },{ KEY_ESC,K_BREAK,SAME },{ KEY_HOME,K_CLEAR,SAME },
    { KEY_BACKSPACE,K_LEFT,SAME },{ KEY_LEFT,K_LEFT,SAME },{ KEY_RIGHT,K_RIGHT,SAME },{ KEY_UP,K_UP,SAME },{ KEY_DOWN,K_DOWN,SAME },
    { KEY_SPACE,K_SPACE,SAME },{ KEY_LEFTBRACE,K_AT,SAME },{ KEY_COMMA,K_COMMA,SAME },{ KEY_DOT,K_DOT,SAME },{ KEY_SLASH,K_SLASH,SAME },
    { KEY_SEMICOLON,K_SEMICOLON,K_COLON },{ KEY_APOSTROPHE,(K_0+7)|S,(K_0+2)|S },{ KEY_MINUS,K_MINUS,SAME },
    { KEY_EQUAL,K_MINUS|S,K_SEMICOLON|S },{ KEY_KPASTERISK,K_COLON|S,SAME },{ KEY_KPPLUS,K_SEMICOLON|S,SAME },
    { KEY_LEFTALT,K_ALT,SAME },{ KEY_RIGHTALT,K_ALT,SAME },{ KEY_LEFTCTRL,K_CTRL,SAME },{ KEY_RIGHTCTRL,K_CTRL,SAME },
    { KEY_F1,K_F1,SAME },{ KEY_F2,K_F2,SAME }
};

static uint8_t rows[8];                                                             // What is down, as the CoCo has them

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

#define DOWN_FRAMES     (4)
#define KEY_FRAMES      (8)
#define LINE_FRAMES     (20)                                                        // After ENTER, for BASIC to do it

static char typing[512];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

void KEYType(const char *text) {
    strncpy(typing,text,sizeof(typing) - 1);
    typeAt = typeFrame = 0;
}
bool KEYIsTyping(void) { return typeAt >= 0; }

static int _Code(char c) {
    static const char plain[] = "01234567" "89:;,-./\n",shifted[] = "\x01!\"#$%&'()*+<=>?";
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= '@' && c <= 'Z') return c - '@';
    if (c == ' ') return K_SPACE;
    const char *p = strchr(plain,c),*q = strchr(shifted,c);
    if (p != NULL) return K_0 + (p - plain);
    return (q != NULL) ? (K_0 + (q - shifted)) | S : -1;
}

/**
 * @return     The key that is being typed, or -1
 */
static int _Typed(void) {
    if (typeAt < 0) return -1;
    const char c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return -1; }
    const int code = (typeFrame < DOWN_FRAMES) ? _Code(c) : -1;
    if (++typeFrame >= ((c == '\n') ? LINE_FRAMES : KEY_FRAMES)) { typeFrame = 0;typeAt++; }
    return code;
}

// *******************************************************************************************
//
//                                      What is pressed
//
// *******************************************************************************************

static void _Press(int key) { rows[key >> 3] |= 1 << (key & 7); }

static struct { int across,down;bool button; } pads[2] = { { 32,32,false },{ 32,32,false } };
static uint8_t held[2];

void KEYSetJoystick(int n,int across,int down,bool button) { pads[n].across = across;pads[n].down = down;pads[n].button = button; }
void KEYHoldJoystick(int n,uint8_t bits) { held[n] = bits; }

static void _Joysticks(void) {
    coco.buttons = 0;
    for (int n = 0;n < 2;n++) {
        uint8_t bits = held[n];
        if (n == 0) {
            if (KBDIsUSBKeyDown(KEY_KP4)) bits |= JOY_LEFT;
            if (KBDIsUSBKeyDown(KEY_KP6)) bits |= JOY_RIGHT;
            if (KBDIsUSBKeyDown(KEY_KP8)) bits |= JOY_UP;
            if (KBDIsUSBKeyDown(KEY_KP2)) bits |= JOY_DOWN;
            if (KBDIsUSBKeyDown(KEY_KP0)) bits |= JOY_BUTTON;
        }
        coco.joystick[n * 2] = (bits & JOY_LEFT) ? 0 : (bits & JOY_RIGHT) ? 63 : pads[n].across;
        coco.joystick[n * 2 + 1] = (bits & JOY_UP) ? 0 : (bits & JOY_DOWN) ? 63 : pads[n].down;
        if ((bits & JOY_BUTTON) || pads[n].button) coco.buttons |= 1 << n;
    }
}

void KEYUpdate(void) {
    _Joysticks();
    bool isShift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    const bool wasShift = isShift;
    memset(rows,0,sizeof(rows));
    for (int i = 0;i < 26;i++) if (KBDIsUSBKeyDown(KEY_A + i)) _Press(1 + i);
    for (int i = 0;i < 10;i++) if (KBDIsUSBKeyDown(KEY_1 + i)) _Press(K_0 + (i + 1) % 10);
    for (unsigned i = 0;i < sizeof(keyMap) / sizeof(keyMap[0]);i++) if (KBDIsUSBKeyDown(keyMap[i].key)) {
        if (wasShift && keyMap[i].shifted == SAME) { _Press(keyMap[i].code & ~S);continue; }
        const uint8_t code = wasShift ? keyMap[i].shifted : keyMap[i].code;
        _Press(code & ~S);
        isShift = (code & S) != 0;
    }
    static int quiet = 0;                                                           // BASIC doesn't look while it uses a tape or a disk.
    quiet = (TPEIsMoving() || FDCIsBusy(&coco.fdc)) ? 0 : quiet + 1;
    const int typed = (quiet < QUIET) ? -1 : _Typed();
    if (typed >= 0) { _Press(typed & ~S);if (typed & S) isShift = true; }
    if (isShift) _Press(COCO_SHIFT);
    if (coco.model == MODEL_COCO3) {                                                // Its GIME can interrupt for a key that is in a column
        static bool wasDown = false;                                                // that is low.
        const bool isDown = KEYRows(PIAPins(&coco.pia[0],PIA_B)) != 0x7F;
        if (isDown && !wasDown) GMEInterrupt(GIME_KEYBOARD);
        wasDown = isDown;
    }
}

/**
 * @brief      The Dragon has the same keys, with the two rows of digits first.
 */
uint8_t KEYRows(uint8_t columns) {
    const bool isDragon = CCOGetModelInfo(coco.model)->isDragon;
    uint8_t pins = 0x7F;
    for (int i = 0;i < 7;i++) {
        const int from = (isDragon && i < 6) ? (i + 4) % 6 : i;
        if (rows[from] & ~columns) pins &= ~(1 << i);
    }
    return pins;
}
