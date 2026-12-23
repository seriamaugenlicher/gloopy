/* A 2x scaler that smooths diagonal edges.

   The picture is doubled first. Then, for every source pixel, the neighbours
   decide whether it sits on a step of a nearly horizontal or nearly vertical
   edge; if it does, the step's length in both directions decides how many
   doubled pixels take the neighbour's colour, which bevels the step. Single
   corners get a smaller fix. Colours are only ever copied, never mixed. */
#include "bios.h"

#define PIX(x, y) W(s + 512 * (y) + 2 * (x))

/* Which end of a step is visible: 1 both, 2 the first, 3 the second, 0 none. */
static u32 edge_kind(u32 a, u32 b) {
  return a ? (b ? 1 : 2) : (b ? 3 : 0);
}

/* A step that meets another one only counts for half. */
static u32 halve_length(u32 k) {
  return k > 20 || k == 2 ? 0 : k / 2;
}

/* How far a step continues, comparing the two sides of the edge pixel by pixel. The
   walk stops at the end of the picture in memory, not at the end of a row. */
static u32 edge_length(u32 a, u32 b, s32 step, u32 lower) {
  u32 a0 = W(a), b0 = W(b), a1 = W(a + step), b1 = W(b + step), k = 0;
  u32 thin = b1 != b0 && a1 == a0 && a1 != b1;
  for (;; k++, a += step, b += step) {
    u32 boundary = k && (a < lower || a >= lower + 0x1c000);
    if (thin) {
      u32 bk = W(b), ak = W(a), next = W(a + step);
      if (bk == a0 || boundary || (k && ak != next)) {
        if (boundary)
          return k;
        if (ak != next)
          return halve_length(k);
        return k;
      }
    } else {
      u32 bk = W(b), ak = W(a);
      if (bk != b0 || boundary || (k && ak == b0)) {
        if (boundary)
          return k;
        if (ak == b0)
          return halve_length(k);
        return k;
      }
    }
  }
}

/* Copy one colour to `count` pixels, staying inside the doubled picture. */
static void copy_along_edge(u32 start, u32 color, s32 step, u32 count, u32 lower) {
  if (!count || start < lower || start >= lower + 0x1c000)
    return;
  u32 v = W(color);
  do {
    W(start) = v;
    start += step;
  } while (--count && start >= lower && start < lower + 0x1c000);
}

/* The kind of single corner at a pixel, 0 if none. `mirror` is 1, or -1 to look at the
   mirror image. */
static u32 corner_kind(u32 s, s32 mirror) {
  u32 o = PIX(0, 0), n = PIX(0, -1), e = PIX(mirror, 0), w = PIX(-mirror, 0),
      south = PIX(0, 1);
  u32 nw = PIX(-mirror, -1), ne = PIX(mirror, -1), sw = PIX(-mirror, 1),
      se = PIX(mirror, 1);
  if (o == south && o == w && o == nw && o == sw && o == se) {
    if (o == n || o == e)
      return 0;
    u32 q = o == ne, extra = n == PIX(mirror, -2) || e == PIX(2 * mirror, -1);
    return extra ? (!q ? 2 : 0) : 1;
  }
  if (n == ne && n == PIX(0, -2) && n == PIX(mirror, -2) && n == e &&
      n == PIX(-mirror, -2)) {
    if (o == n || nw == n)
      return 0;
    u32 q = w == n, extra = o == sw || PIX(-2 * mirror, 0) == nw;
    return extra ? (!q ? 2 : 0) : 3;
  }
  return 0;
}

/* The four directions are 1 and 2 for steps along a row to the left and right, 3
   and 4 for steps along a column. PIX(x, y) is a source pixel near this one. */
u32 smooth_edges(u32 src, u32 dst, u32 lower) {
  for (u32 y = 0; y < 112; y++)
    for (u32 x = 0; x < 128; x++) {
      u32 s = src + y * 512 + x * 2, d = dst + y * 1024 + x * 4;
      u32 o = PIX(0, 0), n = PIX(0, -1), e = PIX(1, 0), south = PIX(0, 1),
          w = PIX(-1, 0);
      u32 nw = PIX(-1, -1), ne = PIX(1, -1), sw = PIX(-1, 1), se = PIX(1, 1);
      u32 c[5] = {0, 0, 0, 0, 0}, l[5] = {0, 0, 0, 0, 0}, m[5] = {0, 0, 0, 0, 0},
          z[5] = {0, 0, 0, 0, 0};
      if (o != n && n == e && n == ne)
        c[1] = edge_kind(n == nw, e == PIX(2, 0) && e != PIX(2, 1));
      if (!c[1] && e != south && o == south && o == se)
        c[1] = edge_kind(o == w && o != nw, se == PIX(2, 1));
      if (o != n && n == w && n == nw)
        c[2] = edge_kind(n == ne, w == PIX(-2, 0) && w != PIX(-2, 1));
      if (!c[2] && w != south && o == south && o == sw)
        c[2] = edge_kind(o == e && o != ne, sw == PIX(-2, 1));
      if (o != south && south == w && south == sw)
        c[3] = edge_kind(w == nw, south == PIX(0, 2) && south != PIX(1, 2));
      if (!c[3] && south != o && o == e && o == se)
        c[3] = edge_kind(o == n && o != nw, se == PIX(1, 2));
      if (o != south && south == e && south == se)
        c[4] = edge_kind(e == ne && e != n, south == PIX(0, 2) && south != PIX(-1, 2));
      if (!c[4] && south != o && o == w && o == sw)
        c[4] = edge_kind(o == n && o != ne, sw == PIX(-1, 2) && sw != PIX(0, 2));
      for (u32 i = 1; i <= 4; i++)
        if (c[i]) {
          if (i <= 2) {
            s32 step = i == 1 ? -2 : 2;
            l[i] = (u8)edge_length(s, s - 512, step, lower);
            m[i] = (u8)edge_length(s - step, s + 512 - step, -step, lower);
          } else {
            s32 col = i == 3 ? -2 : 2;
            l[i] = (u8)edge_length(s, s + col, -512, lower);
            m[i] = (u8)edge_length(s + 512, s + 512 - col, 512, lower);
          }
          z[i] = (u8)(l[i] + m[i]);
        }
      u32 direction = c[1] ? 1 : 0;
      for (u32 i = 2; i <= 4; i++)
        if (z[i] > z[i - 1])
          direction = i;
      if (direction) {
        u32 i = direction, a = l[i] * 2, b = m[i] * 2, k1, k2, p = d;
        if ((u16)(a - b) >= 8 && a >= 4 && b >= 4) {
          k1 = (3 * a + b + 8) / 16;
          k2 = (a + 3 * b + 8) / 16;
        } else {
          u32 q = (a + b + 4) / 8;
          k1 = a == 2 ? 0 : q;
          k2 = b == 2 ? 0 : q;
        }
        if (i == 1) {
          p += 2;
          if (c[i] != 3)
            copy_along_edge(p, p - 512, -2, k1, dst);
          if (c[i] != 2)
            copy_along_edge(p + 0x202, p + 0x402, 2, k2, dst);
        }
        if (i == 2) {
          if (c[i] != 3)
            copy_along_edge(p, p - 512, 2, k1, dst);
          if (c[i] != 2)
            copy_along_edge(p + 0x1fe, p + 0x3fe, -2, k2, dst);
        }
        if (i == 3) {
          p += 512;
          if (c[i] != 3)
            copy_along_edge(p, p - 2, -512, k1, dst);
          if (c[i] != 2)
            copy_along_edge(p + 0x202, p + 0x204, 512, k2, dst);
        }
        if (i == 4) {
          p += 514;
          if (c[i] != 3)
            copy_along_edge(p, p + 2, -512, k1, dst);
          if (c[i] != 2)
            copy_along_edge(p + 0x1fe, p + 0x1fc, 512, k2, dst);
        }
      } else {
        u32 h = corner_kind(s, 1), j = 0, p = d;
        if (h) {
          j = h == 2 ? 15 : 5;
          if (h == 1)
            p += 4;
        } else {
          h = corner_kind(s, -1);
          if (h) {
            j = h == 2 ? 16 : 6;
            if (h == 1)
              p -= 4;
          }
        }
        u32 upper = dst + 0x1c000;
        if (j == 5 && p - 0x604 >= dst && p + 0x402 < upper) {
          W(p - 2) = W(p);
          W(p - 512) = W(p);
        }
        if (j == 6 && p - 0x5fa >= dst && p + 0x400 < upper) {
          W(p - 0x1fe) = W(p);
          W(p + 4) = W(p);
        }
        if (j == 15 && p - 0x1fc >= dst && p + 2 < upper)
          W(p + 2) = W(p + 4);
        if (j == 16 && p - 0x202 >= dst && p < upper)
          W(p) = W(p - 2);
      }
    }
  return 52;
}

u32 double_and_smooth(u32 src, u32 dst, u32 lower) {
  double_pixels(src, dst);
  return smooth_edges(src, dst, lower);
}

/* The compiler clears the arrays above with this. */
void *memset(void *dst, int value, u32 n) {
  volatile u8 *p = dst;
  while (n--)
    *p++ = value;
  return dst;
}
