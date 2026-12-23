/* Music: the serial port to the sound chip, the chip's control word, and the
   track player that a timer interrupt drives.

   Player state (supplied by the program; offsets are part of the interface):
     +0  address of the data after the current event header
     +4  end of the bytes waiting in the buffer
     +8  ticks left before the current event, then +9 its code
     +10 bit 0 is set once anything has been sent
     +11 a byte the caller passes to play_track, kept for the following track
     +12 address of the first event, for looping
     +16 and +20 the position saved while send_event_now runs
     +24 the state's own address, +28 the table of track addresses
     +36 the MIDI buffer, up to the size the caller gives

   A track is a two-byte tempo, a two-byte sound control word, then events: a
   delay byte and a code byte. Codes 1-253 are followed by that many MIDI bytes;
   0 is a delay only, 254 ends the track (two bytes name the next one, or FFFF)
   and 255 goes back to the first event. Tracks may start at odd addresses, so
   they are read a byte at a time. */
#include "bios.h"

/* Make the event at `at` the current one. */
static void take_event_header(u32 state, u32 at) {
  B(state + 8) = B(at);
  B(state + 9) = B(at + 1);
  L(state) = at + 2;
}

/* Send the current event's bytes by DMA channel 1. The direct way sends them from
   the track and waits for its turn; the buffered way copies them to the state's
   buffer and can add to a transfer that is still running. */
static u32 send_event(u32 state, u32 size, u32 direct) {
  u32 finished = W(DMA_CHCR(1)) & 2;
  u32 count = B(state + 9), src = L(state), busy = (B(state + 10) & 1) && !finished,
      end = state + 36;
  if (!busy) {
    if (!finished)
      B(state + 10) |= 1;
    if (count > size - 36)
      return 2;
  } else if (direct)
    return 0;
  else {
    W(DMA_CHCR(1)) = 0x1700;
    end = L(state + 4);
    if (end - (state + 36) + count > size)
      return 1;
  }
  if (!direct)
    dma_and_wait(2, src, end, count, 0x5c11);
  if (!busy) {
    (void)W(DMA_CHCR(1));
    W(DMA_CHCR(1)) = 0;
    L(DMA_SAR(1)) = direct ? src : end;
    L(DMA_DAR(1)) = TDR1;
    W(DMA_COUNT(1)) = count;
  } else
    W(DMA_COUNT(1)) = W(DMA_COUNT(1)) + count;
  L(state + 4) = end + count;
  take_event_header(state, src + count);
  W(DMA_CHCR(1)) = 0x1701;
  return busy ? 3 : 0;
}

/* Restart the sound chip. The control word is held for four frames at each step. */
void reset_sound_chip(u32 variant) {
  wait_frame();
  W(SOUND_CTRL) = 0;
  wait_four_frames();
  W(SOUND_CTRL) = 0x10;
  wait_four_frames();
  W(SOUND_CTRL) = 0;
  wait_four_frames();
  W(SOUND_CTRL) = 0x20;
  wait_four_frames();
  if (variant <= 2) {
    W(SOUND_CTRL) = variant == 0 ? 0x24 : variant == 1 ? 0x28 : 0x22;
    wait_four_frames();
    W(SOUND_CTRL) = 0x20;
    wait_four_frames();
  }
  if (variant == 1) {
    W(SOUND_CTRL) = 0x22;
    wait_four_frames();
    W(SOUND_CTRL) = 0x20;
    wait_four_frames();
  }
}

void set_sound_control(u32 flag, u32 shift) {
  u16 word = flag ? 0x40 : 0x200;
  while (shift--) {
    __asm__ volatile("shll %0" : "+r"(word));
  }
  wait_frame();
  W(SOUND_CTRL) = 0;
  wait_four_frames();
  W(SOUND_CTRL) = word;
  wait_four_frames();
}

void pulse_sound_control(void) {
  wait_frame();
  W(SOUND_CTRL) = 0;
  wait_four_frames();
  W(SOUND_CTRL) = 1;
  wait_four_frames();
  W(SOUND_CTRL) = 0;
  wait_four_frames();
}

/* Serial port 1 at 31,250 bits a second, timer 0 as the tick, and DMA channels 1
   and 2 stopped. */
void start_midi_port(void) {
  B(SCR1) = 0;
  B(SMR1) = 0;
  B(BRR1) = 15;
  B(SCR1) = 0;
  (void)B(TSR0);
  B(TSNC) &= 0xfe;
  B(TMDR) &= 0xfe;
  B(TIOR0) = 0;
  B(TSR0) = 0;
  B(TCNT0) = 0;
  B(TIER0) = 1;
  B(TCR0) = 0x23;
  (void)W(DMA_CHCR(1));
  W(DMA_CHCR(1)) = 0;
  (void)W(DMA_CHCR(2));
  W(DMA_CHCR(2)) = 0;
  for (volatile int i = 0; i < 100; i++) {
  }
  B(SCR1) = 0xa0;
}

/* Start track `index`: its tempo, its sound control word, its first event. */
void play_track(u32 state, u32 param, u32 index, u32 table) {
  L(state + 24) = state;
  B(state + 11) = param;
  L(state + 28) = table;
  B(TSTR) &= 0xfe;
  u32 at = L(table + index * 4);
  W(GRA0) = ((u32)B(at) << 8) | B(at + 1);
  W(SOUND_CTRL) = ((u32)B(at + 2) << 8) | B(at + 3);
  L(state + 12) = at + 4;
  take_event_header(state, at + 4);
  B(TCNT0) = 0;
  B(TSTR) |= 1;
}

/* One timer tick. Returns 0 when nothing special happened, 1 at the end of a track
   or when the buffer is full, 2 when an event is too long, 3 after adding to a
   transfer. An event that could not be sent is tried again on the next tick. */
u32 track_tick(u32 state, u32 size, u32 direct) {
  B(TSR0) &= 0xf8;
  for (;;) {
    if (B(state + 8) > 1) {
      B(state + 8)--;
      return 0;
    }
    u32 code = B(state + 9);
    if (code == 255) {
      take_event_header(state, L(state + 12));
      continue;
    }
    if (code == 0) {
      take_event_header(state, L(state));
      return 0;
    }
    if (code == 254) {
      B(TSTR) &= 0xfe;
      u32 end = L(state);
      u32 next = ((u32)B(end) << 8) | B(end + 1);
      if (next != 0xffff)
        play_track(state, B(state + 11), next, L(state + 28));
      return 1;
    }
    return send_event(state, size, direct);
  }
}

u32 track_tick_buffered(u32 state, u32 size) {
  return track_tick(state, size, 0);
}

u32 track_tick_direct(u32 state, u32 size) {
  return track_tick(state, size, 1);
}

/* Send one event (such as a sound effect) in between those of the running track. */
u32 send_event_now(u32 state, u32 size, u32 index, u32 table) {
  u32 sr;
  __asm__ volatile("stc sr,%0" : "=r"(sr));
  __asm__ volatile("ldc %0,sr" ::"r"(sr | 0xf0) : "memory");
  L(state + 16) = L(state);
  W(state + 20) = W(state + 8);
  take_event_header(state, L(table + index * 4));
  (void)send_event(state, size, 0);
  L(state) = L(state + 16);
  W(state + 8) = W(state + 20);
  __asm__ volatile("ldc %0,sr" ::"r"(sr) : "memory");
  return (s32)(s16)W(state + 20);
}
