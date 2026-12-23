"""The fixed addresses that programs call, and the routine behind each one.

A game reaches the BIOS by jumping to an absolute address, so these addresses
are the interface and never move. The routines themselves can live anywhere;
layout.py puts a branch at each address below. There are four kinds of entry:

call       a C function. MACH, MACL and PR are kept, and up to four stack
           arguments are passed on. `status_in_r4` also returns R0 in R4.
jump       an assembly routine, entered with the caller's registers as they are
           (`scratch` names the register used to get there).
registers  a C function that is given all of the caller's registers in memory
           and may change them, for routines whose callers rely on more than R0.
           `option` is an extra argument, where one function serves several entries.
interrupt  a C function called from an interrupt with a pointer and a size;
           `keep_mac` also saves MACH and MACL.
"""


def call(address, routine, status_in_r4=False):
    return dict(kind='call', address=address, routine=routine, status_in_r4=status_in_r4)


def jump(address, routine, scratch='r0'):
    return dict(kind='jump', address=address, routine=routine, scratch=scratch)


def registers(address, routine, option=None):
    return dict(kind='registers', address=address, routine=routine, option=option)


def interrupt(address, routine, pointer, size, keep_mac=False):
    return dict(kind='interrupt', address=address, routine=routine,
                pointer=pointer, size=size, keep_mac=keep_mac)


def handler(address, routine):
    """An assembly interrupt handler: every register must arrive untouched."""
    return dict(kind='handler', address=address, routine=routine)


ENTRIES = [
    # Start-up and faults
    jump(0x0400, 'reset'),
    call(0x05e4, 'clear_with_dma'),
    call(0x0604, 'stop_safely'),
    call(0x0668, 'set_pad_scan'),
    # Printer
    jump(0x069c, 'set_print_head'),
    jump(0x06d4, 'print_entry'),
    jump(0x0fd2, 'print_return'),
    call(0x0fd6, 'print_picture', status_in_r4=True),
    call(0x101c, 'print_screen_mono', status_in_r4=True),
    call(0x1064, 'print_screen_colour'),
    jump(0x1408, 'head_temperature_class'),
    jump(0x15d4, 'start_motor_timer'),
    jump(0x15f2, 'stop_motor_timer'),
    jump(0x15fe, 'start_sensor_timer'),
    jump(0x1656, 'stop_sensor_timer'),
    jump(0x1b76, 'move_motor'),
    call(0x1c2c, 'reset_paper_feed'),
    handler(0x128e, 'print_dma_done_irq'),
    handler(0x1e1c, 'motor_step_irq'),
    handler(0x1f5e, 'sensor_sample_irq'),
    # Colours, and two printer readings that homebrew uses
    registers(0x2d68, 'inverse_grey_regs'),
    registers(0x2dc6, 'blend_bytes_regs'),
    registers(0x2de4, 'blend_colours_regs'),
    registers(0x115c, 'seal_type_regs'),
    registers(0x13b0, 'sample_analog_regs'),
    # Memory
    call(0x3e64, 'fill_bytes'),
    registers(0x3e9c, 'copy_units_regs'),
    call(0x3ef0, 'copy_bytes'),
    jump(0x4368, 'sum_halfwords'),
    call(0x7cf8, 'clear_rectangle'),
    # Bitmaps
    call(0x3f48, 'blit_8_to_8bpp'),
    call(0x3fd8, 'blit_4_to_8bpp'),
    call(0x40dc, 'blit_8_to_4bpp'),
    jump(0x4188, 'blit_4_to_4bpp_regs'),
    call(0x429c, 'copy_to_bitmap_layer'),
    registers(0x544c, 'blit_transparent_regs'),
    call(0x55fc, 'pack_8_to_4bpp'),
    registers(0x5a30, 'pattern_row_regs', 0),
    registers(0x5a8e, 'pattern_row_regs', 1),
    jump(0x5b72, 'extract_channel_regs'),
    call(0x5892, 'fill_span_4bpp'),
    call(0x64cc, 'double_pixels'),
    call(0x6524, 'halve_pixels'),
    call(0x76f6, 'smooth_edges'),
    call(0x7cd2, 'double_and_smooth'),
    # Lines and region fills
    call(0x5794, 'draw_line_8bpp'),
    call(0x57f4, 'draw_line_4bpp'),
    call(0x5924, 'clip_line'),
    call(0x37a0, 'draw_polyline'),
    call(0x452c, 'draw_strokes'),
    call(0x4640, 'fill_with_colour'),
    call(0x49a4, 'fill_with_pattern'),
    call(0x47a4, 'fill_from_seeds'),
    # Point lists and filled shapes
    call(0x2f74, 'expand_curves'),
    call(0x36fc, 'clamp_points'),
    call(0x3736, 'find_bounds'),
    call(0x4e34, 'rotate_points'),
    call(0x4fe4, 'scale_points'),
    call(0x5474, 'move_points'),
    call(0x54b8, 'unpack_points'),
    call(0x5574, 'mirror_points_x'),
    call(0x55b8, 'mirror_points_y'),
    call(0x39ac, 'mark_layer_edges'),
    call(0x3560, 'paint_layers'),
    jump(0x3566, 'paint_layers_regs'),
    registers(0x509a, 'paint_shape_regs'),
    call(0x5138, 'paint_shape_pattern'),
    registers(0x36ba, 'paint_layers_tight_regs'),
    call(0x51c8, 'mark_edges'),
    call(0x5638, 'mark_path_edges'),
    # Compression
    call(0x437c, 'unpack_runs_4bpp'),
    call(0x445c, 'unpack_runs_8bpp'),
    call(0x4b20, 'pack_runs'),
    call(0x4ba8, 'collect_runs'),
    call(0x4c38, 'encode_runs'),
    registers(0x4d22, 'run_cost_regs'),
    call(0x7d38, 'unpack_lz_table8'),
    call(0x7d96, 'unpack_lz_table16'),
    call(0x7e16, 'unpack_lz_plain'),
    # Arithmetic
    registers(0x2e68, 'multiply_regs', 1),
    registers(0x2e72, 'multiply_regs', 0),
    registers(0x2e7c, 'divide_regs', 0),
    registers(0x2ea6, 'divide_regs', 1),
    registers(0x2ede, 'divide_regs', 2),
    call(0x5b28, 'divide_s32_s16'),
    call(0x5b52, 'multiply_divide'),
    # Tile characters and glyphs
    call(0x5bcc, 'upload_characters'),
    registers(0x5cdc, 'copy_characters_regs', 0),
    registers(0x5d02, 'copy_characters_regs', 1),
    registers(0x5d22, 'copy_characters_regs', 2),
    registers(0x5d80, 'copy_characters_regs', 3),
    registers(0x5dd4, 'copy_characters_regs', 4),
    registers(0x5df8, 'copy_characters_regs', 5),
    registers(0x5e1c, 'copy_characters_regs', 6),
    registers(0x5e52, 'copy_characters_regs', 7),
    registers(0x5eda, 'copy_characters_regs', 8),
    registers(0x5f12, 'copy_characters_regs', 9),
    registers(0x5e86, 'copy_characters_regs', 10),
    registers(0x5eb0, 'copy_characters_regs', 11),
    call(0x5f4c, 'draw_glyphs_4bit'),
    call(0x6028, 'draw_glyphs_8bit'),
    call(0x60a4, 'expand_2bpp'),
    call(0x60d4, 'make_2bpp_table'),
    call(0x6644, 'make_masks_4bit'),
    call(0x6688, 'make_masks_8bit'),
    # Music
    call(0x613c, 'start_midi_port'),
    call(0x61a0, 'play_track'),
    call(0x61b8, 'send_event_now'),
    call(0x6238, 'track_tick_buffered'),
    call(0x63a8, 'track_tick_direct'),
    interrupt(0x134c, 'track_tick_direct', pointer=0x0900000c, size=0x58, keep_mac=True),
    interrupt(0x648c, 'track_tick_buffered', pointer=0x0900003c, size=0x90),
    call(0x6ac0, 'reset_sound_chip'),
    call(0x6b50, 'set_sound_control'),
    call(0x6b86, 'pulse_sound_control'),
    # Frame waits and video command lists
    jump(0x6a5a, 'wait_frame_regs', scratch='r1'),
    call(0x6aa4, 'wait_four_frames'),
    call(0x66d0, 'run_commands'),
    call(0x6a0e, 'run_commands_if_any'),
    call(0x6a48, 'run_commands_next_frame'),
]

# Interrupts taken while a program still uses the vector table at address 0.
# Every other vector leads to stop_safely.
VECTORS = {72: 0x128e, 80: 0x134c, 88: 0x1f5e, 93: 0x1e1c}

# Addresses that hold data or a few fixed instructions instead of a branch.
FIXED = {
    0x0600: ['.long 0'],                # the zero that clear_with_dma copies
    0x0fd0: ['nop'],                    # an accepted print falls into 0x0fd2
    0x2de0: ['.word 0xffff'],           # not a routine: calling it is an illegal instruction
    0x5b70: ['mov.l @r15,r3'],          # takes the bias from the stack, then runs 0x5b72
    0x15fa: ['rts', 'nop'],             # the return of stop_motor_timer
    0x5c78: ['rts', 'nop'],             # defined to do nothing
    # A track that sends one program change to each of the first four channels and
    # ends, and the one-entry track table that points to it. Programs play it to
    # stop their music.
    0x7f74: ['.word 0xa000, 0x0924      ! tempo, sound control',
             '.byte 1, 8                ! after one tick, eight MIDI bytes:',
             '.byte 0xc0,0x55, 0xc1,0x55, 0xc2,0x55, 0xc3,0x55',
             '.byte 1, 0xfe, 0xff, 0xff ! end, with no track to follow'],
    0x7f88: ['.long 0x7f74'],
}

# Internal addresses of the interface that no known program calls. They return
# at once.
UNUSED = [
    0x10ac, 0x10f4, 0x1140, 0x1174, 0x1198, 0x1248, 0x1464, 0x157e, 0x1662,
    0x1690, 0x17f4, 0x19bc, 0x1a0c, 0x1b9c, 0x1c04, 0x1ca0, 0x1cf4, 0x1dde,
    0x212e, 0x2148, 0x2382, 0x2598, 0x2798, 0x2a24, 0x2ad0, 0x2b0e, 0x2b48,
    0x3088, 0x35e6, 0x394e, 0x3c76, 0x3c84, 0x3f30, 0x4444, 0x4cde, 0x5060,
    0x542e, 0x543a, 0x587a, 0x58d4, 0x58fa, 0x5a1a, 0x61d8, 0x62b2, 0x6374,
    0x6422, 0x6bc0, 0x6c0c, 0x6c8a, 0x6cdc, 0x6d56, 0x6da4, 0x6e20, 0x769c,
    0x773e, 0x7748, 0x7ae8, 0x7afe, 0x7b20, 0x7b40, 0x7ea4, 0x7f3c,
]
