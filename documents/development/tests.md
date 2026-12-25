# The tests

All run on the PC. None needs the board, or ROMs.

| | Against | |
| --- | --- | --- |
| `make -C source/components/cpu6809/test lines` | Worked out | The 6809's HALT, SYNC, NMI, and two at once. GitHub runs it |
| `make -C source/components/cpu6809/test` | Its own programs, and 1607 instructions' cycles | All of the 6809. It needs `lwasm` |
| `make -C source/components/wd1793/test test` | Worked out | The disk controller. GitHub runs it |
| `python3 source/tests/debugger/debugger.py` | | The debugger's keys. It needs the ROMs |

Not scripts, but done by hand : pictures beside MAME's (`../validation.md`).

A run that ends by itself, and leaves a picture to look at :

```
build/coco -headless -speed 0 -frames 600 -type 'PRINT 6*7\n' -screenshot out.ppm
```
