# The machine : `components/coco`

| | |
| --- | --- |
| `coco_memory.c` | RAM, ROMs and the memory map. The 6809 is built into it |
| `coco_machine.c` | The models, the PIAs, the chips' addresses, reset, and running a frame |
| `coco_run.c` | Frames at the right speed, turbo's share, and pausing |
| `coco_vdg.c` | The 6847, and NTSC's false colours |
| `coco_gime.c` | A CoCo 3's memory map, interrupts and timer, and which bytes each line shows |
| `coco_gime_video.c` | Turning those into colours. On the board this is on core 1 |
| `coco_video.c` | Putting the lines on the display. The same |
| `coco_sound.c` | The DAC's levels, with their times, made into samples on core 1 |
| `coco_keyboard.c` | Keys, joysticks, and typing by itself |
| `coco_tape.c` | Tapes : the signal, both ways |
| `coco_disk.c` | Both disk controllers, and the kinds of file |
| `coco_cartridge.c` | Cartridges, and their banks |

**Memory** is a pointer for each 512 bytes, to read and to write. That small only because a CoCo 3 can have `FE00-FEFF` on its own. What can't be written goes to a page that nobody reads. The chips are all above `FF00`, so that is all that the 6809 has to look for.

**Time** is in slow cycles, 57 to a line, whatever the 6809's speed. `lineRate` is how many of the 6809's are in each : 2 when a CoCo 3 is fast, and more with turbo. `CCONow()` says what time it is, in the middle of an instruction.

**Turbo** only changes `lineRate`, once a frame, to fill 95% of the time. It is off while a tape moves, as the 6809 times that itself.

**A line** is copied before it is drawn, so a program can change memory straight afterwards.

**The bus** : reading a GIME register that isn't connected gives the next instruction's byte. `CPU_READ_AT` puts the program counter where `GMERead()` can find it.

**ROMs** can come later. When a model without its ROMs is chosen, they are looked for again.
