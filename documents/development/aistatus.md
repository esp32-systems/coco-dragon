# Where it has got to

**Version 1.0 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (25th December 2026).

For whoever picks this up. Read it first, then `plans.md`.

**A CoCo 2, a CoCo 3, a Dragon 32 and a Dragon 64 start, and run programs from tapes, disks and cartridges**, on the PC and at full speed on the board. `../todo.md` has what is left.

- `../validation.md` has what was tried. Most programs were started, not played, and nobody has listened to the sound.
- `-load` starts what it is given. `-type` waits until the screen says OK.
- The ROMs are in `build/roms/coco` : `../roms.md`. The programs are in the owner's `~/Downloads` : `trivialcrosswords1986fowlerh..zip` (536 tapes, for the Dragon) and `Tandy_TRS80_Color_Computer_2012_04_23.zip` (196 games for the CoCo).
- To compare with MAME : `mame coco3 -flop1 x.dsk`, or `-cart x.rom`. It warns about a character ROM made from ours, but runs.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.
