# Using it

It is a Tandy Color Computer 2 or 3, or a Dragon 32 or 64. (A Color Computer 1 has the same parts as the 2.) It needs ROMs : see `roms.md`.

## On a PC

```
make -C source/coco emulator
build/coco -load game.cas
build/coco -model dragon32 -load game.cas
build/coco -model coco3 -load game.dsk
```

It needs a C compiler, CMake and SDL3. `build/coco --help` lists the options.

| | |
| --- | --- |
| `-model <name>` | `coco2` (as it is without this), `coco3`, `dragon32`, `dragon64` |
| `-load <file>` | A tape, cartridge or disk from the PC. It is started too |
| `-tape` `-cart` `-a` `-b` `-c` `-d` `<path>` | A tape, a cartridge, or a disk in drive 0 to 3, on the storage |
| `-colours <n>` | False colours : 0 none, 1 or 2 which way round |
| `-monitor <name>` | A CoCo 3's : `tv` or `rgb` |
| `-turbo` | The 6809 as fast as it will go |
| `-realtape` | Tapes at their real speed |
| `-realdisk` | Disks at their real speed |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is ENTER |
| `-frames <n>` `-screenshot <file>` `-dump <file>` | Run for so long, then save the picture, or 64K of memory |
| `-debug` | Start in the debugger |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Keys

Letters, digits and most signs are as they are on the PC's keys. The signs over the digits are where the CoCo has them. The others :

| | |
| --- | --- |
| Escape | BREAK |
| Home | CLEAR |
| Backspace, left arrow | The left arrow, which rubs out |
| `[` | @ |
| Alt, Ctrl, F1, F2 | The same, on a CoCo 3 |
| Print Screen | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo |
| Ctrl-Escape | Restart, as if it was turned off and on |

Gamepads are the joysticks, and the first is the right one. Any of the four buttons fires. The number pad is the right joystick too, with 0 to fire.

## Tapes

"Restart, and load the tape" types `CLOAD` or `CLOADM` as the tape needs, and runs it. While the tape moves everything goes as fast as it can, unless "Tapes" in the menu is "Real".

To save, choose "(make an empty one here)" for the tape, then `CSAVE "NAME"`. Its file is made when something is recorded.

## Disks

| | |
| --- | --- |
| CoCo | `DIR`, `RUN "NAME"`, `LOADM "NAME":EXEC`, `DOS` for OS-9 |
| Dragon | `DIR`, `RUN "NAME"`, `BOOT` |

While a program uses a disk everything goes as fast as it can, unless "Disks" in the menu is "Real". A game that loads as it plays will hurry for that moment, so choose "Real" for those.

`.dsk`, `.jvc`, `.vdk`, `.dmk` and `.os9` files can be used. The controller is only there if a disk was in a drive when the computer restarted. "(make an empty one here)" makes a disk that is formatted, as the machine that is chosen would : a CoCo's `.dsk`, or a Dragon's `.vdk`. What is written to a disk is saved soon after the last of it.

## The menu

It chooses the model, tape, cartridge, disks, speeds, colours and volume. The model and the cartridge change at the next restart. What you choose is kept in `coco.cfg`, which on the board is in `/coco` on the SD card.

- **6809** : "Turbo" gives the processor all the time there is. The picture and the clock stay as they were, but most games are then far too fast.
- **False colours** : on an American television, thin black and white lines look blue and red. Many CoCo games are drawn that way. Which is which changes each time a real one is turned on, so if a game's colours look wrong, try the other. Dragons don't have them.
- **CoCo 3's monitor** : its games ask which you have. Answer the same as the menu says.
