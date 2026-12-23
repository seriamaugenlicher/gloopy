/* Plain fills and copies. */
#include "bios.h"

void fill_bytes(u32 dst, s32 count, u32 value) {
  while (count-- > 0)
    B(dst++) = value;
}

/* Returns the end of the destination if a high mode bit is set, else of the source. */
u32 copy_bytes(u32 src, u32 dst, u32 count, u32 mode) {
  while (count--) {
    B(dst++) = B(src++);
  }
  return mode & 0xf0 ? dst : src;
}

/* Clear part of a 16-bit picture. `pitch` and `width` are in halfwords. */
void clear_rectangle(u32 base, u32 pitch, s32 width, s32 height) {
  for (s32 y = 0; y < height; y++)
    for (s32 x = 0; x < width; x++)
      W(base + y * pitch * 2 + x * 2) = 0;
}
