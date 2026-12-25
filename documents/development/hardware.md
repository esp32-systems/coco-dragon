# The real machines

From MAME's drivers, which were read for facts, and from general knowledge. The machines' ROMs, and the programs in `../validation.md`, work with it as it is here.

| | CoCo 1 and 2 | Dragon 32 and 64 | CoCo 3 |
| --- | --- | --- | --- |
| Crystal | 14.31818MHz | 14.218MHz | 14.31818MHz (doubled) |
| 6809 | 0.895MHz | 0.889MHz | 0.895 or 1.79MHz |
| Cycles in a line | 57 | 57 | 57, slow ones |
| Lines | 262, the picture from 38 | 312, from 63 | 263 |
| Frames a second | 60 | 50 | 60 |
| Memory | Up to 64K | 32K or 64K | 128K or 512K |
| Memory and picture | SAM (6883), 6847 | The same | GIME, which does both |

## Memory, but for the CoCo 3

| | |
| --- | --- |
| `0000-7FFF` | RAM. With the SAM's P1, its other half |
| `8000-9FFF` | Extended BASIC, or the Dragon's ROM |
| `A000-BFFF` | BASIC, or the Dragon's ROM |
| `C000-FEFF` | A cartridge, or the disk controller's ROM |
| `FF00-FF03` | PIA 0 : the keyboard, joysticks' buttons, and what is compared with the DAC |
| `FF04-FF07` | The Dragon 64's 6551 |
| `FF20-FF23` | PIA 1 : the DAC, tape, 6847's mode, sound |
| `FF40-FF5F` | The disk controller, or a cartridge's bank |
| `FFC0-FFDF` | The SAM : each bit is cleared by the even address, and set by the odd one |
| `FFE0-FFFF` | The vectors, from `BFE0` |

With the SAM's TY, `8000-FEFF` is RAM.

## Interrupts

| | |
| --- | --- |
| PIA 0, CA1 | HS, at each line. IRQ |
| PIA 0, CB1 | FS : falls at the end of the picture. IRQ, for BASIC's clock and keyboard |
| PIA 1, CA1 | The serial port. FIRQ |
| PIA 1, CB1 | The cartridge. One with a ROM joins it to a clock, and so starts itself. FIRQ |

## Disks

| | CoCo | DragonDOS |
| --- | --- | --- |
| Chip | WD1773 at `FF48` | WD2797 at `FF40` |
| Register | `FF40` : drives 0 to 2 (bits 0 to 2), motor 3, NMI 5, side or drive 3 is 6, HALT 7 | `FF48` : drive (bits 0 and 1), motor 2, NMI 5 |
| Each byte | The 6809 is halted until it is there | FIRQ |
| The end | NMI | NMI |

**HALT stops the 6809 one instruction late**, if it is that CPU's own access that caused it : the line is looked at before the end of each instruction. Disk BASIC needs it. Without it, the last byte of each sector isn't stored.

## The GIME

| | |
| --- | --- |
| `FF90` | 7 the 6847's modes, 6 the memory map, 5 IRQ, 4 FIRQ, 3 keep `FE00-FEFF`, 2 the disk controller's addresses, 1-0 which ROM |
| `FF91` | 5 the timer's clock, 0 which map |
| `FF92` `FF93` | Which interrupts are IRQ, and FIRQ. Read, they say which have happened, and forget them. 5 timer, 4 line, 3 end of picture, 1 keyboard, 0 cartridge |
| `FF94` `FF95` | The timer, 12 bits. It starts when `FF94` is written |
| `FF98` | 7 graphics, 4 no colour on a television, 2-0 lines in a row |
| `FF99` | 6-5 how many lines, 4-2 how wide, 1-0 colours |
| `FF9A` `FF9C` | The border, and scrolling down |
| `FF9D-FF9F` | Where the picture is, in 8 bytes, and scrolling across |
| `FFA0-FFAF` | The two maps : an 8K block for each 8K |
| `FFB0-FFBF` | 16 colours, of 64 |

- **Blocks `3C` to `3F` are ROM**, unless TY is set. A 32K cartridge's first 16K is at `C000`, and its second at `8000`.
- **Bits 6 and 7 of the map and colours aren't connected.** They read as the last byte on the bus, which is the next instruction's. Tetris needs it, to know that this is a CoCo 3.
