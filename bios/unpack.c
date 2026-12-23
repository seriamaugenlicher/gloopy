/* Decompression.

   Run-length pictures: a header (width, height, address of the symbol table,
   address of the bits) and a table (number of symbols, width of a run digit,
   the symbols). The bits hold a symbol index, then 1 for a single pixel, or 0
   and the extra pixels of a run as digits, each followed by 1 on the last.

   LZ data: the unpacked size, the sizes of the reference and literal streams, a
   table of common codes in two of the variants, the two streams, and last the
   control bits that say what comes next. */
#include "bios.h"

/* Read bits from halfwords, highest first. */
u32 read_bits(struct bits *b, u32 n) {
  u32 v = 0;
  while (n--) {
    if (!b->left) {
      b->word = W(b->p);
      b->p += 2;
      b->left = 16;
    }
    v = (v << 1) | ((b->word >> --b->left) & 1);
  }
  return v;
}

static void unpack_runs(u32 image, u32 out, u32 byte_pixels) {
  u32 count = (u32)W(image) * W(image + 2), table = L(image + 4), symbols = B(table),
      index_bits = 1, produced = 0, pending = 0;
  if (symbols == 0)
    index_bits = byte_pixels ? 8 : 32;
  else
    while ((1UL << index_bits) < symbols)
      index_bits++;
  struct bits bits = {L(image + 8), 0, 0};
  while (produced < count) {
    u32 symbol = B(table + 2 + read_bits(&bits, index_bits)), run = 1;
    for (;;) {
      while (run-- && produced < count) {
        if (byte_pixels)
          B(out++) = symbol;
        else if (produced & 1)
          B(out++) = pending | symbol;
        else
          pending = symbol << 4;
        produced++;
      }
      if (produced >= count)
        return;
      if (read_bits(&bits, 1))
        break;
      run = 0;
      do {
        run = (run << B(table + 1)) | read_bits(&bits, B(table + 1));
      } while (!read_bits(&bits, 1));
      while (run-- && produced < count) {
        if (byte_pixels)
          B(out++) = symbol;
        else if (produced & 1)
          B(out++) = pending | symbol;
        else
          pending = symbol << 4;
        produced++;
      }
      break;
    }
  }
}

void unpack_runs_4bpp(u32 image, u32 out) {
  unpack_runs(image, out, 0);
}

void unpack_runs_8bpp(u32 image, u32 out) {
  unpack_runs(image, out, 1);
}

/* Read bits from bytes, lowest first; the first one read ends up
   highest. */
static u32 read_control_bits(struct bits *b, u32 n) {
  u32 v = 0;
  while (n--) {
    if (!b->left) {
      b->word = B(b->p++);
      b->left = 8;
    }
    v = (v << 1) | (b->word & 1);
    b->word >>= 1;
    b->left--;
  }
  return v;
}

/* `variant` 0 and 1 have a table of 8 or 16 common codes, 2 has none. A reference
   gives a distance and a length; the bytes may also be copied backwards. */
static void unpack_lz(u32 src, u32 out, u32 variant) {
  s32 remaining = W(src);
  u32 reference_size = W(src + 2), literal_size = W(src + 4), table = src + 6,
      reference = table + (variant == 0   ? 8
                           : variant == 1 ? 16
                                          : 0),
      literal = reference + reference_size;
  struct bits bits = {literal + literal_size, 0, 0};
  while (remaining > 0) {
    if (!read_control_bits(&bits, 1)) {
      B(out++) = B(literal++);
      remaining--;
      continue;
    }
    u32 length = 0, offset = 0, reverse = 0, value;
    if (!read_control_bits(&bits, 1)) {
      if (variant != 2)
        goto short_ref;
      value = ((u32)B(reference) << 8) | B(reference + 1);
      reference += 2;
      offset = (value >> 5) + 1;
      reverse = value & 16;
      length = (value & 15) + 3;
      if (length == 18) {
        do {
          value = read_control_bits(&bits, 4);
          length += value;
        } while (value == 15);
      }
    } else if (variant == 0) {
      value = read_control_bits(&bits, 3);
      if (value >= 2) {
        B(out++) = B(table + value);
        remaining--;
        continue;
      }
      value = B(table + value);
      goto short_value;
    } else if (!read_control_bits(&bits, 1)) {
      value = ((u32)B(reference) << 8) | B(reference + 1);
      reference += 2;
      if (variant == 1) {
        offset = (value >> 5) + 1;
        reverse = value & 16;
        length = (value >> 1) & 7;
        if (value & 1)
          length = length * 16 + read_control_bits(&bits, 4);
        length += 3;
      } else {
        offset = (value >> 1) + 1;
        reverse = value & 1;
        length = B(reference++) + 4;
      }
    } else {
      if (variant == 2)
        goto short_ref;
      value = read_control_bits(&bits, 4);
      if (value >= 4) {
        B(out++) = B(table + value);
        remaining--;
        continue;
      }
      value = B(table + value);
      goto short_value;
    }
    goto copy;
  short_ref:
    value = B(reference++);
  short_value:
    offset = (value >> 3) + 1;
    length = (value & 7) + 2;
    if ((value & 7) == 7) {
      do {
        value = read_control_bits(&bits, 4);
        length += value;
      } while (value == 15);
    }
  copy:
    remaining -= length;
    u32 from = out - offset;
    while (length--) {
      B(out++) = B(from);
      from += reverse ? -1 : 1;
    }
  }
}

void unpack_lz_table8(u32 src, u32 out) {
  unpack_lz(src, out, 0);
}

void unpack_lz_table16(u32 src, u32 out) {
  unpack_lz(src, out, 1);
}

void unpack_lz_plain(u32 src, u32 out) {
  unpack_lz(src, out, 2);
}
