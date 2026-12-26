# The parts

| | |
| --- | --- |
| `coco.md` | The machine : `components/coco` |
| `cpu.md` | The 6809, and its debugger |
| `others.md` | The rest, which most of the emulators here share |

**Which lines are drawn.** `VIDLine()` keeps a checksum of each line, in memory on the chip, and only queues those that have changed. Copying them all to the queue, which is off the chip, took longer than making the checksums.
