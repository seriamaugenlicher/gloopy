/* Routines whose callers use more than the result in R0.

   Each is given the caller's registers as an array, may change them, and the
   glue code from layout.py loads them back: r[0] to r[14] are R0 to R14, then PR,
   MACL, MACH and SR; STACK(n) is the caller's n-th stack argument. Many of the
   values left in registers look like leftovers, but programs can see them. */
#include "bios.h"

#define PR 15
#define MACL 16
#define MACH 17
#define SR 18
#define STACK(n) r[19 + (n)]

/* Copy to characters laid out eight to a row. A picture that starts too far right
   wraps to the start of the row. Large 4-bit pictures at some columns land
   elsewhere; the first branch gives them the places programs expect. */
void copy_characters(u32 src, u32 dst, u32 pitch, u32 first, u32 size, u32 bpp) {
  u32 c = first & 7, bytes = bpp == 8 ? 8 : 4;
  static const u8 widths[] = {1, 2, 2, 4, 8}, heights[] = {1, 2, 4, 4, 8};
  if (bpp == 4 && ((size == 3 && c >= 6) || size == 4)) {
    for (u32 h = 0; h < (size == 4 ? 2UL : 1UL); h++)
      for (u32 t = 0; t < (size == 4 ? 2UL : 1UL); t++)
        for (u32 g = 0; g < 2; g++)
          for (u32 y = 0; y < 4; y++)
            for (u32 row = 0; row < 8; row++)
              for (u32 x = 0; x < 2; x++)
                for (u32 b = 0; b < 8; b += 4) {
                  u32 so = size == 4 ? 16 * h + 32 * t * pitch + 16 * g : 8 * g;
                  u32 d = size == 4 ? (128 - 256 * (c >= 4)) * h + 1024 * t +
                                          (128 - 512 * (c >= 6)) * g
                                    : 0UL - 192 * g;
                  L(dst + d + 64 * (x + 8 * y - 8 * (x == 1 && c == 7)) + 8 * row + b) =
                      L(src + so + 8 * x + (8 * y + row) * pitch + b);
                }
    return;
  }
  for (u32 y = 0; y < heights[size]; y++)
    for (u32 x = 0; x < widths[size]; x++) {
      u32 wrap = (widths[size] >= 8 && x >= 4 && c >= 4) +
                 (widths[size] >= 4 && (x & 3) >= 2 && c >= 6) + ((x & 1) && c == 7);
      for (u32 row = 0; row < 8; row++)
        for (u32 b = 0; b < bytes; b += 4)
          L(dst + bytes * 8 * (x + 8 * y - 8 * wrap) + row * bytes + b) =
              L(src + (8 * y + row) * pitch + x * bytes + b);
    }
}

/* One size and depth for each entry address; see entries.py. */
void copy_characters_regs(u32 *r, u32 code) {
  if (code < 10)
    copy_characters(r[4], r[5], r[1], r[8], code / 2, (code & 1) ? 4 : 8);
  else {
    copy_characters(r[4], r[5], r[1], r[8], 3, 8);
    copy_characters(r[4] + 32 * r[1], r[5] + (code == 10 ? 0x800 : 0x400), r[1], r[8],
                    3, 8);
  }
}

/* Colour to inverted grey, 0 to 31, keeping bit 15. */
void inverse_grey_regs(u32 *r) {
  u32 a = 31 - ((r[4] >> 10) & 31), b = 31 - ((r[4] >> 5) & 31), c = 31 - (r[4] & 31);
  r[7] = 77 * a + 151 * b + 28 * c;
  r[6] = r[7] >> 8;
  if (r[6] > 31)
    r[6] = 31;
  r[0] = r[4] = (r[4] & 0x8000) | r[6];
  r[2] = 0x8000;
  r[3] = 28;
  r[5] = 31;
  r[SR] &= ~1UL;
}

/* Three parts of one byte to one part of another. */
void blend_bytes_regs(u32 *r) {
  r[6] = (u8)r[4] / 4;
  r[5] = (u8)r[5] / 4;
  r[0] = r[4] = r[4] - r[6] + r[5];
}

/* The same mix for each part of a 15-bit colour. */
void blend_colours_regs(u32 *r) {
  u32 a = r[4], b = r[5], out = (a | b) & 0x8000;
  for (u32 i = 0; i < 15; i += 5)
    out |= ((3 * ((a >> i) & 31) + ((b >> i) & 31)) / 4) << i;
  r[0] = r[7] = out;
  r[1] = (b & 0x3e0) / 4;
  r[2] = 0x8000;
  r[3] = (u16)b;
  r[4] = out & 31;
  r[5] = b & 31;
  r[6] = a & 31;
}

/* The three sensor bits that say which seal cartridge is in. */
void seal_type_regs(u32 *r) {
  W(VDP_TRIGGER) = 4;
  r[0] = r[4] = (W(PRINT_SENSORS) >> 4) & 7;
  r[2] = VDP_TRIGGER;
  r[3] = 7;
}

/* The average of 16 readings of an analog input, one per timer period. */
void sample_analog_regs(u32 *r) {
  u32 gbr;
  __asm__ volatile("stc gbr,%0" : "=r"(gbr));
  W(ANALOG_IN) = r[4];
  u16 sum = 0;
  for (u32 i = 0; i < 16; i++) {
    W(VDP_TRIGGER) = 2;
    W(gbr + 0x2a) = 4000;
    (void)B(gbr + 0x25);
    B(gbr + 0x25) = 0xf8;
    W(gbr + 0x26) = 0;
    B(gbr) |= 0xe8;
    while (!(B(gbr + 0x25) & 2)) {
    }
    B(gbr) &= 0xf7;
    B(gbr + 0x25) = 0xf8;
    W(gbr + 0xb8) = 0x5a00;
    r[4] = W(ANALOG_IN) >> 6;
    sum += r[4];
  }
  r[0] = sum / 16;
  r[2] = 16;
  r[3] = 0x162c;
  r[5] = 2;
  r[SR] |= 1;
}

/* 16 by 16 bits, signed or unsigned. */
void multiply_regs(u32 *r, u32 sign) {
  r[0] = sign ? (s16)r[4] * (s16)r[5] : (u16)r[4] * (u16)r[5];
}

/* Unsigned, signed 16-bit or signed 32-bit. */
void divide_regs(u32 *r, u32 kind) {
  r[0] = kind == 0   ? divide_u32_u16(r[4], r[5])
         : kind == 1 ? (u32)divide_s16(r[4], r[5])
                     : (u32)divide_s32(r[4], r[5]);
}

/* run_cost, leaving R4 after the list. */
void run_cost_regs(u32 *r) {
  r[0] = run_cost(r[4], r[5]);
  while (W(r[4]) != 65535)
    r[4] += 2;
  r[4] += 2;
}

/* Copy in units of 1, 2 or 4 bytes. The length is only tested after a unit is
   copied, so a length below one unit wraps around. */
void copy_units_regs(u32 *r) {
  u32 src = r[4], dst = r[5], n = r[6], s = r[7] & 15, v;
  do {
    v = s == 4 ? L(src) : s == 2 ? (u32)(s32)(s16)W(src) : (u32)(s32)(s8)B(src);
    if (s == 4)
      L(dst) = v;
    else if (s == 2)
      W(dst) = v;
    else
      B(dst) = v;
    src += s == 4 ? 4 : s == 2 ? 2 : 1;
    dst += s;
    n -= s;
  } while (n >= s);
  r[4] = src;
  r[5] = dst;
  r[6] = n - s;
  r[1] = v;
  r[0] = (r[7] & 0xf0) ? dst : src;
}

/* Copy a rectangle of bytes, skipping those that are 0. */
void blit_transparent_regs(u32 *r) {
  u32 src = r[4], dst = STACK(0), w = r[6], h = r[7];
  do {
    u32 n = w;
    do {
      u32 v = B(src++);
      if (v)
        B(dst) = v;
      dst++;
    } while ((s32)--n > 0);
    if ((s32)--h <= 0)
      break;
    src += r[5];
    dst += STACK(1);
  } while (1);
  r[0] = r[4] = src;
  r[1] = dst;
  r[2] = STACK(1);
  r[3] = r[7] = 0;
}

/* Fill a row from a repeating pattern of 2^R7 pixels, of 8 bits or packed 4 bits. A
   packed row that ends in the middle of a byte writes the whole byte. */
void pattern_row_regs(u32 *r, u32 packed) {
  u32 dst = r[4], patt = r[6], width = 1UL << r[7], p = STACK(0) & (width - 1);
  s32 n = r[5];
  r[7] = width;
  if (!packed) {
    if (p || n > 0)
      do {
        B(dst++) = B(patt + p);
        p = (p + 1) & (width - 1);
      } while (--n > 0);
  } else {
    if (p & 1) {
      B(dst) = (B(dst) & 0xf0) | (B(patt + p / 2) & 15);
      dst++;
      n--;
      p++;
      u32 suffix = (width - p) / 2, take = (n > 0 ? (n + 1) / 2 : 1);
      if (take > suffix)
        take = suffix;
      while (take--) {
        B(dst++) = B(patt + p / 2);
        p += 2;
        n -= 2;
      }
      p = 0;
    }
    while (n > 0) {
      B(dst++) = B(patt + p / 2);
      p = (p + 2) & (width - 1);
      n -= 2;
    }
  }
  r[4] = dst;
  r[5] = n;
}

/* Paint a byte mask in an outline and an inside colour, and clear the mask. */
void paint_shape_regs(u32 *r) {
  u32 mask = r[4], rect = r[6], pitch = r[1], outline = B(r[5]), inside = B(r[5] + 1);
  s32 xmin = (s16)W(rect), ymin = (s16)W(rect + 4), width = (s16)W(rect + 2) - xmin + 1,
      rows = (s16)W(rect + 6) - ymin + 1;
  u32 dst = r[7] + (u16)pitch * (u16)ymin + xmin;
  s32 h = rows;
  do {
    u32 parity = 0, fill = 0;
    s32 w = width;
    u32 d = dst;
    do {
      u32 v = B(mask++), c = fill;
      if (v) {
        B(mask - 1) = 0;
        u32 t = (u32)(s32)(s8)v >> 1;
        parity ^= t;
        if (t)
          fill = parity ? inside : 0;
        c = outline ? outline : inside;
      }
      if (c)
        B(d) = c;
      d++;
    } while (--w > 0);
    dst += pitch;
  } while (--h > 0);
  r[4] = mask;
  r[7] = dst;
  r[1] = pitch - width;
  r[6] = outline ? outline : inside;
}

/* The same into a buffer exactly as large as the mask; pixels outside become 0. */
void paint_layers_tight_regs(u32 *r) {
  s32 width = (s16)W(r[6] + 2) - (s16)W(r[6]) + 1,
      rows = (s16)W(r[6] + 6) - (s16)W(r[6] + 4) + 1;
  u32 mask = r[4], dst = r[7], result = 0;
  s32 h = rows;
  do {
    u32 parity = 0;
    s32 w = width;
    do {
      u32 word = W(mask), index = 0, active = 1;
      mask += 2;
      if (!word) {
        u32 l;
        for (l = 0; l < 4; l++)
          if (parity & (1 << l)) {
            index = l * 8;
            break;
          }
        if (l == 4)
          active = 0;
      } else {
        u32 k = 0;
        while (k < 3 && !((word >> (k * 4)) & 7))
          k++;
        for (u32 l = k; l < 4; l++)
          if (word & (8UL << (l * 4)))
            parity ^= 1 << l;
        u32 l;
        for (l = 0; l < k; l++)
          if (parity & (1 << l))
            break;
        index = l < k ? l * 8 : k * 8 + ((word >> (k * 4)) & 7);
      }
      result = active ? index : 0;
      B(dst++) = active ? B(r[5] + index) : 0;
    } while (--w > 0);
  } while (--h > 0);
  r[0] = result;
  r[4] = mask;
  r[7] = dst;
}
