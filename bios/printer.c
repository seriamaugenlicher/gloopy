/* Print calls. print_entry (print.S) is the real entry point; these set up its
   arguments: addresses of the picture, palette, size and format, then flags. */
#include "bios.h"

typedef u32 (*print_entry)(u32 picture, u32 palette, u32 size, u32 flags, u32 p5,
                           u32 format, u32 p7, u32 p8, u32 p9);
#define PRINT ((print_entry)0x6d4)

u32 print_picture(u32 data, u32 palette, u32 dims, u32 flags, u32 p5, u32 format,
                  u32 first, u32 last) {
  u32 f = format;
  return PRINT((u32)&data, (u32)&palette, (u32)&dims, flags, p5 & 255, (u32)&f + 3, 1,
               first & 255, last & 255);
}

u32 print_screen_mono(u32 data, u32 first) {
  u32 palette = 0, dims = 0x00e00100;
  u8 format = 1;
  return PRINT((u32)&data, (u32)&palette, (u32)&dims, 0, 0xf1, (u32)&format, 1, first,
               1);
}

u32 print_screen_colour(u32 data, u32 palette, u32 first) {
  u32 dims = 0x00e00100;
  u8 format = 3;
  return PRINT((u32)&data, (u32)&palette, (u32)&dims, 0, 0xf1, (u32)&format, 1, first,
               1);
}

/* Leave the paper feed timer and motor idle. The motor itself is not moved. */
void reset_paper_feed(void) {
  u32 sr;
  __asm__ volatile("stc sr,%0" : "=r"(sr));
  __asm__ volatile("ldc %0,sr" ::"r"((sr & ~0xf0UL) | 0xe0) : "memory");
  B(TCR3) = 0xc1;
  W(TCNT3) = 0;
  B(IPRD) = 15;
  W(VDP_TRIGGER) = 4;
  W(PRINT_MOTOR) = 0x5a50;
  W(PRINT_SENSORS) &= 255;
  W(TCNT3) = 0;
  B(IPRD) = 0;
  __asm__ volatile("ldc %0,sr" ::"r"(sr | 0xf0) : "memory");
}
