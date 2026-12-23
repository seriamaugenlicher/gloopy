# Built-in BIOS

`gloopy_bios.bin` is a 32 KB replacement for the Casio Loopy's BIOS ROM. The core embeds
it and uses it when no original BIOS file is found. This folder is its source. The
image is committed, so building the core does not need any of what follows.

## Building it

- GCC 13.3.0 and Binutils 2.42 for the `sh-elf` target, C only, with libgcc for `-m1 -mb`.
  Other versions should give a working image, but not the same bytes.
- Python 3.8 or newer, and make.

```sh
make            # build/gloopy_bios.bin
make check      # rebuild, and fail if the committed image is different
make image      # rebuild, and replace the committed image
make clean
```

If the toolchain is not on the PATH as `sh-elf-gcc`, give its prefix:
`make CROSS=/opt/sh/bin/sh-elf-`.

## How it is organised

Programs call the BIOS at fixed addresses. `entries.py` lists every address with the
routine behind it. `layout.py` puts a branch at each address, writes the glue between
the two, and places the routines in the space that is left.

| Files | Contents |
| --- | --- |
| `start.S`, `system.c` | Start-up, hardware set-up, fault handler |
| `video.c` | Frame waits, controller snapshot, video command lists |
| `tiles.c`, `bitmap.c`, `smooth.c` | Characters and glyphs, bitmap copies, the 2x scaler |
| `lines.c`, `clip.c`, `points.c`, `shapes.c`, `fill.c` | Drawing and filling |
| `unpack.c`, `pack.c` | Decompression and compression |
| `sound.c` | Serial port to the sound chip, music player |
| `print.S`, `printer.c`, `mechanism.S` | Seal printer |
| `maths.c`, `memory.c` | Division, plain fills and copies |
| `registers.c`, `assembly.S` | Routines whose callers use more than the result in R0 |
| `bios.h`, `registers.h` | Shared types and prototypes, hardware addresses |

There are no writable globals: a ROM has nowhere to keep them. State lives where the
calling program says, or in the first bytes of work RAM.

## Example: changing a routine

`wait_four_frames` in `video.c` sets how long the sound chip's control word is held:

```c
for (int i = 0; i < 4; i++)
  wait_frame();
```

Change the 4 to 6, run `make image`, and rebuild the core. When a routine changes size,
others may move, which programs do not notice. To add a routine at a new
address, write it in the file it belongs to and give it a line in `entries.py`, such as
`call(0x5060, 'my_routine')`, removing that address from `UNUSED`.

## License

The finished file is released under CC0 1.0. The source in this folder is under the GPL v3, like
the rest of Gloopy.
