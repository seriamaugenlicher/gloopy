/* Glyphs as tile characters, and the lookup tables that turn 1- and 2-bit pixels
   into 4-bit ones. */
#include "bios.h"

/* Turn 16x16 one-bit glyphs into four 4-bit characters each, through a table of
   expanded pixels indexed by 4 or by 8 bits. Four glyphs fill two rows of eight. */
static void draw_glyphs(u32 src, u32 dst, u32 n, u32 table, u32 wide) {
  for (u32 i = 0; i < n; i++) {
    u32 base = dst + (i / 4) * 512 + (i % 4) * 64;
    for (u32 y = 0; y < 16; y++)
      for (u32 x = 0; x < 2; x++) {
        u32 v = B(src + i * 32 + y * 2 + x);
        L(base + (y / 8) * 256 + x * 32 + (y % 8) * 4) =
            wide ? L(table + v * 4)
                 : ((u32)W(table + (v >> 4) * 2) << 16) | W(table + (v & 15) * 2);
      }
  }
}

void draw_glyphs_4bit(u32 src, u32 dst, u32 count, u32 table) {
  draw_glyphs(src, dst, count, table, 0);
}

void draw_glyphs_8bit(u32 src, u32 dst, u32 count, u32 table) {
  draw_glyphs(src, dst, count, table, 1);
}

/* For each 4-bit pattern, its four pixels in the ink and paper colours. */
void make_masks_4bit(u32 ink, u32 paper, u32 dst) {
  for (u32 i = 0; i < 16; i++) {
    u32 v = 0;
    for (int b = 3; b >= 0; b--)
      v = (v << 4) | ((i & (1 << b)) ? ink & 15 : paper & 15);
    W(dst + i * 2) = v;
  }
}

/* The same for 8-bit patterns. */
void make_masks_8bit(u32 ink, u32 paper, u32 dst) {
  for (u32 i = 0; i < 256; i++) {
    u32 v = 0;
    for (int b = 7; b >= 0; b--)
      v = (v << 4) | ((i & (1 << b)) ? ink & 15 : paper & 15);
    L(dst + i * 4) = v;
  }
}

/* For each byte of four 2-bit pixels, the same pixels in four chosen colours. The
   colours stay behind the table. */
void make_2bpp_table(u32 a, u32 b, u32 c, u32 d, u32 dst) {
  B(dst + 512) = a;
  B(dst + 513) = b;
  B(dst + 514) = c;
  B(dst + 515) = d;
  for (u32 i = 0; i < 256; i++) {
    u32 v = 0;
    for (int k = 6; k >= 0; k -= 2)
      v = (v << 4) | B(dst + 512 + ((i >> k) & 3));
    W(dst + i * 2) = v;
  }
}

/* Expand rows of 256 bytes of 2-bit pixels through that table. */
void expand_2bpp(u32 src, u32 dst, u32 rows, u32 table) {
  for (u32 n = 0; n < rows * 128; n++) {
    u32 v = W(src + n * 2);
    L(dst + n * 4) = ((u32)W(table + (v >> 8) * 2) << 16) | W(table + (v & 255) * 2);
  }
}
