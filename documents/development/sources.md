# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| MAME 0.289 : `coco.cpp`, `coco3.cpp`, `gime.cpp`, `6883sam.cpp`, `mc6847.cpp`, `coco_fdc.cpp`, `dragon_fdc.cpp`, `coco_cas.cpp` | Addresses, timing, the GIME's registers and its television's colours. It was also run, to compare pictures |

The rest of `hardware.md` is generally known, and was borne out by programs working. What the ROMs are is in `../roms.md`. They are not free to publish, and aren't in the repository. Nor are the programs that it was tried with.

## Code from the owner's other projects

| | From | |
| --- | --- | --- |
| `environment`, `runtime`, `scripts`, `control`, `roms`, `display`, `usb`, `hid`, `keyboard`, `sound`, `storage`, `network`, `common` | `atari-8-bit`, v1.0, by way of `bbc-master` | Names changed, and the commands are the CoCo's |
| The menu and settings | `bbc-master` | |
| Turbo | `oric` | |
| `cpu6809`, `pia6821` | `dragon-beta` | It runs one more instruction when it halts itself |
| `wd1793` | `bbc-master` | The WD2797's differences added |

`coco` is new.

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.
