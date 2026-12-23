/* Frame waits, the controller snapshot, and command lists: small programs of
   copies and fills that games build in RAM and run while the picture is off. */
#include "bios.h"

/* Wait for the next vertical blank, then copy the three controller words to
   0x09000040, where programs look for them. */
void wait_frame(void) {
  while (W(VDP_VCOUNT) & 0x100) {
  }
  while (!(W(VDP_VCOUNT) & 0x100)) {
  }
  W(WORK_RAM + 0x40) = W(CONTROL_IN0);
  W(WORK_RAM + 0x42) = W(CONTROL_IN1);
  W(WORK_RAM + 0x44) = W(CONTROL_IN2);
}

void wait_four_frames(void) {
  for (int i = 0; i < 4; i++)
    wait_frame();
}

/* Copy a picture into tile video memory as characters. `size` 0 to 4 is 8x8,
   16x16, 16x32, 32x32 or 64x64 pixels. Where characters start depends on the
   background layout, and 4-bit ones follow the 8-bit ones at the character split.
   Nothing is written if the picture would not fit. */
void upload_characters(u32 first, u32 size, u32 format, u32 src, u32 stride) {
  static const u16 bases[] = {0x4000, 0x2000, 0x2000, 0x1000,
                              0x2000, 0x1000, 0x1000, 0x800};
  static const u8 area_rows[] = {0x60, 0x70, 0x70, 0x78, 0x70, 0x78, 0x78, 0x7c},
                  reach[] = {0, 8, 24, 24, 56};
  if (size > 4)
    return;
  u32 layout = W(BG_CTRL) & 7, split = W(CHAR_SPLIT), bpp = format == 8 ? 8 : 4;
  u32 limit = (bpp == 8 ? split / 2 : area_rows[layout] - split) * 16;
  if ((first | 7) + reach[size] >= limit)
    return;
  u32 base = TILE_VRAM + bases[layout] + (bpp == 4 ? split * 512 : 0),
      bytes = bpp == 8 ? 8 : 4;
  copy_characters(src, base + first * bytes * 8, stride, first, size, bpp);
}

/* Run a list of 16-byte commands. The first halfword is the operation:
   0 copy halfwords           1 copy by DMA          2 upload characters
   3 copy colour/tile pairs   4 DMA to a bitmap with flash writing
   5 mask and set             6 fill by DMA          7 DMA with a given control word
   8 fill                     9 copy with strides    10 copy to every other high byte
   0xffff ends the list. Anything else stops here for good. */
void run_commands(u32 list, u32 channel) {
  for (;; list += 16) {
    W(DMAOR) &= 0xfffb;
    u32 op = W(list), src = L(list + 4), dst = L(list + 8), count = W(list + 12);
    if (op == 0xffff)
      return;
    if (op == 2) {
      upload_characters(W(list + 2), W(list + 4), B(list + 6), dst, count);
      continue;
    }
    if (op == 1 || op == 4 || op == 6 || op == 7) {
      if (op == 4)
        W(BM_MEM_CTRL) = 3;
      dma_and_wait(channel, op == 6 ? list + 4 : src, dst, count,
                   op == 6   ? 0x4c19
                   : op == 7 ? W(list + 14)
                             : 0x5c19);
      if (op == 4)
        W(BM_MEM_CTRL) = 0;
      continue;
    }
    for (u32 i = 0; i < count; i++)
      switch (op) {
      case 0:
        W(dst) = W(src);
        src += 2;
        dst += 2;
        break;
      case 3:
        W(dst) = (W(dst) & 0xff00) | (W(src) & 255);
        W(dst + 2) = (W(dst + 2) & 0xfc00) | (W(src + 2) & 0x3ff);
        src += 4;
        dst += 4;
        break;
      case 5:
        W(src) = (W(src) & W(list + 8)) | W(list + 10);
        src += 2;
        break;
      case 8:
        W(dst) = W(list + 4);
        dst += 2;
        break;
      case 9:
        W(dst) = W(src);
        src += W(list + 2) & 0xfffe;
        dst += W(list + 14) & 0xfffe;
        break;
      case 10:
        W(dst) = (W(dst) & 255) | W(src);
        src += 2;
        dst += 4;
        break;
      default:
        for (;;) {
        }
      }
    if (op > 10)
      for (;;) {
      }
  }
}

void run_commands_next_frame(u32 list) {
  wait_frame();
  run_commands(list, 3);
}

/* As above, but an empty list returns without waiting. */
void run_commands_if_any(u32 list) {
  if (W(list) != 0xffff)
    run_commands_next_frame(list);
}
