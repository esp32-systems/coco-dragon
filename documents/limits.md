# What it doesn't do

## What it hasn't got

- The printer and the serial port. A Dragon 64's serial chip is there, with nothing connected to it.
- The Speech/Sound, Orchestra-90 and other cartridges with chips in them. Those with only a ROM work, up to 512K.
- Hard disks, and double-sided `.dsk` files that don't say that they are (`.dmk` and `.vdk` do).
- More than 512K in a CoCo 3, and its 50Hz models.
- A Color Computer 1's older ROMs, and less than 64K.
- A new blank disk can't be made from the menu : copy a blank `.dsk` file.

## What differs

- The SAM's "address dependent" speed (`POKE 65495,0`) is as slow as the normal one. The fast speeds (`POKE 65497,0`) work.
- On a real CoCo 2 the picture is lost at the fast speed. Here it isn't.
- The characters are drawn for this, unless you have the chips' own.
- The picture is made a line at a time. A program that changes the colours within a line isn't followed.
- A `.cas` file has no speeds or gaps in it, so a tape with a loader of its own may not load.
