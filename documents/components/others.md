# The rest

From `atari-8-bit`, by way of `bbc-master`, with only names changed : `display`, `keyboard`, `hid`, `usb`, `storage`, `sound`, `network`, `roms` and `common`. `source/runtime` is what stands in for the board on the PC, with SDL3.

- `source/coco/main.c` has the options and the main loop, `input.c` the special keys, gamepads, typing and starting tapes, `menu.c` the menu, and `settings.c` what is kept.
- `control` answers `scripts/control.py`, by USB or by TCP.
- `wd1793` is both disk controllers. `is2797` chooses the Dragon's.
- A new library part goes in both `source/components/CMakeLists.txt` and `source/runtime/CMakeLists.txt`.
