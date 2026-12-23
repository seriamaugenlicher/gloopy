/* The run-length compressor; unpack.c describes the format. */
#include "bios.h"

struct writer {
  u32 dst, bits, word;
};

/* Split the bytes into runs, and number the distinct values in order of appearance.
   The list of lengths ends with 0xffff. */
u32 collect_runs(u32 src, s32 count, u32 symbols, u32 runs, u32 lengths, u32 map) {
  for (u32 i = 0; i < 256; i++)
    B(map + i) = 255;
  u32 distinct = 0, previous = B(src++), length = 1;
  B(symbols + distinct) = previous;
  B(map + previous) = distinct++;
  while (--count > 0) {
    u32 v = B(src++);
    if (v == previous)
      length = (u16)(length + 1);
    else {
      B(runs++) = previous;
      W(lengths) = length;
      lengths += 2;
      previous = v;
      length = 1;
      if (distinct < 256 && B(map + v) == 255) {
        B(map + v) = distinct;
        B(symbols + distinct++) = v;
      }
    }
  }
  B(runs) = previous;
  W(lengths) = length;
  W(lengths + 2) = 0xffff;
  return distinct;
}

/* The bits needed for the run lengths with digits of `bits` bits. */
u32 run_cost(u32 list, u32 bits) {
  u32 cost = 0, length;
  while ((length = W(list)) != 65535) {
    list += 2;
    if (length <= 1)
      continue;
    length--;
    do {
      cost += bits + 1;
      length >>= bits;
    } while (length);
  }
  return cost;
}

static void write_bits(struct writer *w, u32 value, u32 n) {
  while (n--) {
    w->word = (w->word << 1) | ((value >> n) & 1);
    w->bits++;
    if (!(w->bits & 15)) {
      W(w->dst) = w->word;
      w->dst += 2;
      w->word = 0;
    }
  }
}

/* Returns the number of halfwords written; there is always one after the last
   full one. */
u32 encode_runs(u32 dst, u32 runs, u32 distinct, u32 lengths, u32 digit_bits, u32 map) {
  u32 index_bits = 1;
  while ((1UL << index_bits) < distinct)
    index_bits++;
  struct writer w = {dst, 0, 0};
  u32 length;
  while ((length = W(lengths)) != 65535) {
    lengths += 2;
    write_bits(&w, B(map + B(runs++)), index_bits);
    write_bits(&w, length == 1, 1);
    if (length > 1) {
      u32 v = length - 1, shift = 0;
      while ((v >> (shift + digit_bits)))
        shift += digit_bits;
      for (;;) {
        write_bits(&w, v >> shift, digit_bits);
        write_bits(&w, shift == 0, 1);
        if (!shift)
          break;
        shift -= digit_bits;
      }
    }
  }
  W(w.dst) = w.word << (16 - (w.bits & 15));
  return w.bits / 16 + 1;
}

/* Try digits of 1 to 9 bits and use the one that gives the shortest result. */
u32 pack_runs(u32 src, u32 count, u32 dst, u32 table, u32 runs, u32 lengths, u32 map) {
  u32 distinct = collect_runs(src, count, table + 2, runs, lengths, map),
      best = 0xffffffff, digit_bits = 1;
  for (u32 width = 1; width <= 9; width++) {
    u32 cost = run_cost(lengths, width);
    if (cost <= best) {
      best = cost;
      digit_bits = width;
    }
  }
  B(table) = distinct;
  B(table + 1) = digit_bits;
  return encode_runs(dst, runs, distinct, lengths, digit_bits, map);
}
