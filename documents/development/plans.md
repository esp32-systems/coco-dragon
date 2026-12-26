# The plan

The Tandy Color Computers 1, 2 and 3, and the Dragon 32 and 64, **as one emulator** (the owner's choice : they are nearly the same). For the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md`.

**Started on 25th December 2026.** A box is ticked the moment that part is done.

- **Only the ROMs of the model that is chosen have to be there** (the owner, 25th December 2026). The others can be missing. Choosing a model without its ROMs says which files it needs, and stays as it was.
- The CoCo 1 and 2 and the Dragons have the same chips : 6809, SAM, 6847, and two PIAs. They differ in ROMs, how the keyboard is wired, and disk controllers.
- The CoCo 3 has the GIME in place of the SAM and 6847. It has their modes, its own, and memory in 8K banks.

| Part | From |
| --- | --- |
| The framework | `atari-8-bit`, v1.0, as `bbc-master` has it |
| `cpu6809`, `pia6821` | `waiting/dragon-beta`. Each is to be compared with others, and tested |
| Disk controllers (WD1773, WD2797) | `oric` or `atariste` have relatives of them |
| SAM, 6847, GIME, cartridges, tapes (`.cas`) and disks (`.dsk`) | New |

All the ROMs are in `build/roms/coco`, exactly as MAME has them.

## Phases

Each is done on the PC and builds for the board, and is committed when it is done.

### 1. The framework

- [x] The framework from `atari-8-bit`, renamed. `testdisplay` builds for the PC and the board, with no warnings.
- [x] The 6809 and the PIA from `waiting/dragon-beta`, and their tests pass here. (They need `lwasm`, which isn't on this PC : the programs it had assembled there were used.)
- [x] The board's display : seen with the machine itself, instead of `testdisplay`.
- [x] The 6809's speed in the real memory map on the board : the whole CoCo 2 is 24.6% of core 0, and the Dragon 32 22.2%, at full speed, with the debugger in it. The aim is under 25%.

### 2. The CoCo 2 and Dragon 32 to their prompts

- [x] `components/coco` : memory by the SAM, the two PIAs, the ROMs of the chosen model, interrupts, a frame.
- [x] `control` put back in both `CMakeLists.txt` lists, with this machine's commands.
- [x] The debugger, on Scroll Lock. `source/tests/debugger/debugger.py` tries its keys.
- [x] The 6847 : text, semigraphics and all the graphics modes. The keyboard, wired as each has it.
- [x] **Done when** a line of BASIC that is typed runs, on a CoCo 2 and a Dragon 32. (On the PC and the board.)

### 3. The rest of the CoCo 1, 2 and the Dragons

- [x] NTSC's false colours. The 6 bit sound, the joysticks, the cassette and `.cas` files. Cartridges.
- [x] The WD1773 and WD2797, and `.dsk` files. The Dragon 64's memory and serial chip.
- [x] **Done when** 20 programs from the owner's files do as they do in MAME. (23 did : 11 cartridges and 12 tapes. MAME had a stand-in for the 6847's character ROM. Of the owner's 544 tapes, only about 6 don't start : two are bad copies, and one mixes the two machines' ROM addresses.)

### 4. The CoCo 3

- [x] The GIME : memory, its text and graphics, interrupts and the timer, 1.79MHz. OS-9 level 2 starts, on the PC and the board. 16 cartridges and 23 disks look as they do in MAME, or better.
- [x] On the board it is 29% of core 0 at the slow speed, and 48% at 1.79MHz.

### 5. Finishing

- [x] The menu, settings and turbo : 11 times as fast on the board, as a CoCo 2.
- [x] It builds for Windows.
- [x] All the documents.
- [x] Its repository, and version 1.0.

## Its clocks

From MAME's drivers, to be checked when `hardware.md` is written. The CPU's clock is the crystal divided by 16, or by 8 when the SAM is told.

| | Crystal | 6809 | Lines | Frames a second |
| --- | --- | --- | --- | --- |
| CoCo 1 and 2 | 14.31818MHz | 0.895MHz | 262 | 60 |
| Dragon 32 and 64 | 14.218MHz | 0.889MHz | 312 | 50 |

MAME is on this PC, to compare with.

## After version 1.0

- [ ] 1. Version 1.1 : empty disks, and less of core 0

## Put off till later

- The 6847's own characters (`mc6847_charset.bin`, 280 bytes) aren't on this PC. The ones here were drawn for this, and the file is used if it is with the ROMs.
- The SAM's "address dependent" speed (`$FFD7`) runs at the slow speed. Its fast speed (`$FFD9`) works.
