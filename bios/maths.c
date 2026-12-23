/* Division with defined results for a zero divisor. */
#include "bios.h"

/* The quotient is 16 bits. Dividing by 0 gives the complement of the high half. */
u32 divide_u32_u16(u32 a, u32 b) {
  b = (u16)b;
  return b ? (u16)(a / b) : 65535 - (a >> 16);
}

s32 divide_s16(s32 a, s32 b) {
  a = (s16)a;
  b = (s16)b;
  return !b ? (a < 0 ? 1 : -1) : (s16)(a / b);
}

s32 divide_s32(s32 a, s32 b) {
  return !b ? (a < 0 ? 1 : -1) : b == -1 ? (s32)(0UL - (u32)a) : a / b;
}

s32 divide_s32_s16(s32 a, s32 b) {
  return a / (s16)b;
}
