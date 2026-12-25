# The plan

The Tandy Color Computers 1, 2 and 3, and the Dragon 32 and 64, **as one emulator** (the owner's choice : they are nearly the same). For the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md`.

Not started. It comes after `bbc-master`, `amstrad-cpc` and `apple-ii`.

- **Only the ROMs of the model that is chosen have to be there** (the owner, 25th December 2026). The others can be missing. Choosing a model without its ROMs says which files it needs, and stays as it was.
- The CoCo 1 and 2 and the Dragons have the same chips : 6809, SAM, 6847, and two PIAs. They differ in ROMs, how the keyboard is wired, and disk controllers.
- The CoCo 3 has the GIME in place of the SAM and 6847. It has their modes, its own, and memory in 8K banks.

| Part | From |
| --- | --- |
| The framework | `atari-8-bit`, v1.0, as `bbc-master` has it |
| `cpu6809`, `pia6821` | `waiting/dragon-beta`. Each is to be compared with others, and tested |
| Disk controllers (WD1773, WD2797) | `oric` or `atariste` have relatives of them |
| SAM, 6847, GIME, cartridges, tapes (`.cas`) and disks (`.dsk`) | New |

## Put off till later

| Question | What was done meanwhile |
| --- | --- |
| The Dragon's ROMs | The owner was asked for `dragon32` and `dragon64`. All the CoCo's are here, in `build/roms/coco`, exactly as MAME has them |
