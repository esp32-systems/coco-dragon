# The ROMs

They aren't included, as they are copyright and aren't free to publish.

**Put them in `/roms/coco` on the SD card.** On a PC that is `roms/coco`, in the directory that the program is in, or `build/roms/coco` if you built it yourself.

Only those of the model that you choose have to be there. If a model's ROMs are missing, the menu passes over it and says which file it needs.

| File | Model | Size | |
| --- | --- | --- | --- |
| `bas12.rom` | CoCo 2 | 8K | Color BASIC 1.2 |
| `extbas11.rom` | CoCo 2 | 8K | Extended Color BASIC 1.1 |
| `coco3.rom` | CoCo 3 | 32K | All of its BASIC, 2.0 |
| `dragon_data_ltd_1-0.ic18` | Dragon 32 | 8K | BASIC, first half |
| `dragon_data_ltd_1-1.ic17` | Dragon 32 | 8K | BASIC, second half |
| `d64_1.rom` | Dragon 64 | 16K | BASIC, for 32K |
| `d64_2.rom` | Dragon 64 | 16K | BASIC, for 64K. It starts without it, but can't change to 64K |
| `disk11.rom` | CoCo 2 and 3 | 8K | Disk BASIC 1.1. Only for disks |
| `ddos10.rom` | Dragons | 8K | DragonDOS 1.0. Only for disks |
| `mc6847_charset.bin` | All | 280 | The 6847's own characters. Without it, some drawn for this are used |
| `gime_charset.bin` | CoCo 3 | 640 | The GIME's own characters, the same |

The last two haven't been tried with the real files, as they weren't to be had.

## Where to get them

There is no official place to download them. They can be read from the chips of a machine that you own, with an EPROM reader : the names are those that MAME uses.

## Their SHA-256s

These are of the files that it was tested with. They weren't compared with any from an official source, as there is none.

| | |
| --- | --- |
| `bas12.rom` | `40413d0f8bc1bb345ffe49404b3bf645a5417b02f32266536f6566dbf9ca70fb` |
| `extbas11.rom` | `a18f270d3495d82b9f515de049f46253a623a2d9b1bb226c9ad338508344c5ee` |
| `coco3.rom` | `ad358430568250eb8330a37f85361d9ce67e5ae6d5a28c17b31802cd3953a5d2` |
| `dragon_data_ltd_1-0.ic18` | `d45d1b0f26063398de80494c196d8993e71e2e1d0078ebf91b22421c8610d0d2` |
| `dragon_data_ltd_1-1.ic17` | `cc133d50aa30f0acfa36f6607aeb49493f3fcf678e4d422b324591950404a9ed` |
| `d64_1.rom` | `706d3865234494332afebd83ec78e8736b072b5e9fa503f977d5a343218f4347` |
| `d64_2.rom` | `c3d0b8fd92020c939ec97388402d10b3890e6e26455963d50cc00b5f9cd68fa5` |
| `disk11.rom` | `1c40c5a74e72edaeecc2511fee1aab347eae2c3d5fc6778cb622e3df14d63157` |
| `ddos10.rom` | `6dfc01c48e325032a025dbba7539796e0e56452a98fa6eece87f259cb9e4284f` |
