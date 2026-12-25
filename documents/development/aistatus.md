# Where it has got to

**Phase 2 of 5, but for the debugger** : a CoCo 2 and a Dragon 32 start and run BASIC, on the PC and at full speed on the board. The machine is `components/coco`. There is no sound, joystick, tape or disk yet. `plans.md` has what is next. The programs to test with are in the owner's `~/Downloads` :

- `trivialcrosswords1986fowlerh..zip` : 536 tapes (`.cas`), for the Dragon.
- `Tandy_TRS80_Color_Computer_2012_04_23.zip` : 196 games for the CoCo, as disks, cartridges and tapes. About 20 are for the CoCo 3, though only 4 say so in their names : among others Arkanoid, Castle of Tharoggad, GFL Football II, Koronis Rift, Mind-Roll, Rad Warrior, Rampage, Robocop, Shanghai, Silpheed, Soko-Ban, Springster, Super Pitfall, Tetris and Thexder. That is from general knowledge, not from trying them.

**Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores. The board is shared : see `/aux/systems/board.md` first.
