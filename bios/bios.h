/* Types, memory access and the functions shared between files. */
#ifndef BIOS_H
#define BIOS_H

#include "registers.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef signed char s8;
typedef signed short s16;
typedef signed long s32;

/* Addresses are plain numbers, and memory is read and written with B (byte),
   W (halfword) and L (longword). Every access is volatile: it may be hardware, or
   memory that an interrupt or a DMA transfer changes. */
#define B(address) (*(volatile u8 *)(address))
#define W(address) (*(volatile u16 *)(address))
#define L(address) (*(volatile u32 *)(address))

/* Bits left in a compressed stream. */
struct bits {
  u32 p, word, left;
};

/* Run a DMA transfer. The control word reads back changed once it has ended. */
static inline void dma_and_wait(u32 channel, u32 src, u32 dst, u32 count, u32 control) {
  L(DMA_SAR(channel)) = src;
  L(DMA_DAR(channel)) = dst;
  W(DMA_COUNT(channel)) = count;
  (void)W(DMA_CHCR(channel));
  W(DMA_CHCR(channel)) = control;
  while (W(DMA_CHCR(channel)) == control) {
  }
}

static inline s32 magnitude(s32 x) {
  return x < 0 ? -x : x;
}

/* Functions, by file. */

/* video.c */
void wait_frame(void);
void wait_four_frames(void);
void upload_characters(u32 first, u32 size, u32 format, u32 src, u32 stride);
void run_commands(u32 list, u32 channel);
void run_commands_next_frame(u32 list);
void run_commands_if_any(u32 list);

/* lines.c */
void set_nibble(u32 address, u32 low, u32 colour);
u32 draw_line_8bpp(u32 start, s32 dx, s32 dy, u32 colour, s32 pitch);
u32 draw_line_4bpp(u32 start, s32 dx, s32 dy, u32 colour, s32 pitch, u32 low);
void draw_polyline(u32 list, u32 table, u32 base, u32 pitch, u32 height,
                   u32 byte_pixels);

/* clip.c */
s32 multiply_divide(s32 a, s32 b, s32 divisor);
u32 clip_line(u32 xp, u32 yp, u32 xq, u32 yq, u32 rect);

/* tiles.c */
void draw_glyphs_4bit(u32 src, u32 dst, u32 count, u32 table);
void draw_glyphs_8bit(u32 src, u32 dst, u32 count, u32 table);
void make_masks_4bit(u32 ink, u32 paper, u32 dst);
void make_masks_8bit(u32 ink, u32 paper, u32 dst);
void make_2bpp_table(u32 a, u32 b, u32 c, u32 d, u32 dst);
void expand_2bpp(u32 src, u32 dst, u32 rows, u32 table);

/* points.c */
u32 move_points(u32 src, u32 dst, s32 dx, s32 dy);
u32 rotate_points(u32 src, u32 dst, u32 centre, s32 degrees);
u32 scale_points(u32 src, u32 dst, u32 factor_x, u32 factor_y, u32 centre);
u32 mirror_points_x(u32 src, u32 dst, s32 axis);
u32 mirror_points_y(u32 src, u32 dst, s32 axis);
u32 clamp_points(u32 src, u32 dst, u32 max_x, u32 max_y);
void find_bounds(u32 list, u32 box, s32 widen);
void expand_curves(u32 src, u32 dst, u32 step);
u32 unpack_points(u32 src, u32 dst, s32 dx, s32 dy);

/* shapes.c */
u32 mark_layer_edges(u32 list, u32 mask, u32 rect);
u32 mark_edges(u32 list, u32 mask, u32 rect);
u32 mark_path_edges(u32 list, u32 unused, u32 mask, u32 unused2, u32 rect, u32 curve,
                    u32 temp);
u32 paint_layers(u32 mask, u32 table, u32 rect, u32 dst, u32 pitch, u32 height,
                 u32 pos);
void paint_shape_pattern(u32 mask, u32 colors, u32 rect, u32 dst, u32 pitch,
                         u32 pattern, u32 side);
u32 draw_strokes(u32 record, u32 dst, u32 pitch, u32 n);

/* sound.c */
void reset_sound_chip(u32 variant);
void set_sound_control(u32 flag, u32 shift);
void pulse_sound_control(void);
void start_midi_port(void);
void play_track(u32 state, u32 param, u32 index, u32 table);
u32 track_tick(u32 state, u32 size, u32 direct);
u32 track_tick_buffered(u32 state, u32 size);
u32 track_tick_direct(u32 state, u32 size);
u32 send_event_now(u32 state, u32 size, u32 index, u32 table);

/* bitmap.c */
void double_pixels(u32 src, u32 dst);
void halve_pixels(u32 src, u32 dst);
void fill_span_4bpp(u32 dst, u32 count, u32 colour, u32 low);
u32 pack_8_to_4bpp(u32 src, u32 dst, u32 width, u32 skip, u32 dstskip, u32 rows);
u32 blit_8_to_8bpp(u32 src, s32 width, s32 rows, u32 offset, u32 base, u32 pitch,
                   u32 anchor);
void blit_4_to_8bpp(u32 src, u32 width, u32 rows, u32 pos, u32 base, u32 pitch,
                    u32 offset);
void blit_8_to_4bpp(u32 src, u32 width, u32 rows, u32 pos, u32 base, u32 pitch,
                    u32 offset);
void blit_4_to_4bpp(u32 src, u32 width, u32 rows, u32 pos, u32 base, u32 pitch,
                    u32 offset);
void copy_to_bitmap_layer(u32 src, u32 pitch, u32 rows, u32 rect, u32 offset,
                          u32 layer);
u32 extract_channel(u32 src, u32 dst, s32 width, s32 rows, u32 bias, s32 selector);

/* system.c */
void clear_with_dma(u32 dst, u32 halfwords);
void start_hardware(void);
void stop_safely(void);
u32 set_pad_scan(u32 device, u32 option);

/* maths.c */
u32 divide_u32_u16(u32 a, u32 b);
s32 divide_s16(s32 a, s32 b);
s32 divide_s32(s32 a, s32 b);
s32 divide_s32_s16(s32 a, s32 b);

/* fill.c */
u32 fill_with_colour(u32 x, u32 y, u32 colour, u32 old, u32 base, s32 width,
                     s32 height, u32 end);
u32 fill_with_pattern(u32 x, u32 y, u32 pattern, u32 side, u32 base, s32 width,
                      s32 height, u32 end);
u32 fill_from_seeds(u32 record, u32 base, s32 width, s32 height, u32 end);

/* registers.c */
void copy_characters(u32 src, u32 dst, u32 pitch, u32 first, u32 size, u32 bpp);
void copy_characters_regs(u32 *r, u32 code);
void inverse_grey_regs(u32 *r);
void blend_bytes_regs(u32 *r);
void blend_colours_regs(u32 *r);
void seal_type_regs(u32 *r);
void sample_analog_regs(u32 *r);
void multiply_regs(u32 *r, u32 sign);
void divide_regs(u32 *r, u32 kind);
void run_cost_regs(u32 *r);
void copy_units_regs(u32 *r);
void blit_transparent_regs(u32 *r);
void pattern_row_regs(u32 *r, u32 packed);
void paint_shape_regs(u32 *r);
void paint_layers_tight_regs(u32 *r);

/* smooth.c */
u32 smooth_edges(u32 src, u32 dst, u32 lower);
u32 double_and_smooth(u32 src, u32 dst, u32 lower);
void *memset(void *dst, int value, u32 n);

/* printer.c */
u32 print_picture(u32 data, u32 palette, u32 dims, u32 flags, u32 p5, u32 format,
                  u32 first, u32 last);
u32 print_screen_mono(u32 data, u32 first);
u32 print_screen_colour(u32 data, u32 palette, u32 first);
void reset_paper_feed(void);

/* pack.c */
u32 collect_runs(u32 src, s32 count, u32 symbols, u32 runs, u32 lengths, u32 map);
u32 run_cost(u32 list, u32 bits);
u32 encode_runs(u32 dst, u32 runs, u32 distinct, u32 lengths, u32 digit_bits, u32 map);
u32 pack_runs(u32 src, u32 count, u32 dst, u32 table, u32 runs, u32 lengths, u32 map);

/* unpack.c */
u32 read_bits(struct bits *b, u32 n);
void unpack_runs_4bpp(u32 image, u32 out);
void unpack_runs_8bpp(u32 image, u32 out);
void unpack_lz_table8(u32 src, u32 out);
void unpack_lz_table16(u32 src, u32 out);
void unpack_lz_plain(u32 src, u32 out);

/* memory.c */
void fill_bytes(u32 dst, s32 count, u32 value);
u32 copy_bytes(u32 src, u32 dst, u32 count, u32 mode);
void clear_rectangle(u32 base, u32 pitch, s32 width, s32 height);

#endif
