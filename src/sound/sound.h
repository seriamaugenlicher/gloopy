/*
Casio Loopy sound implementation by kasami, 2023-2024.
Features a reverse-engineered uPD937 synth engine, MIDI retiming, EQ filtering and resampling.

This implementation is INCOMPLETE, but mostly sufficient for Loopy emulation running original game
software. It is missing playback of the internal demo tune (used by some games) and rhythm presets
(not used) as the formats are currently unknown, and the synth core also lacks some small details.

The code is messy and will probably stay that way until a more complete implementation (standalone
uPD937 library?) replaces it in the future. It was ported from a Java prototype, and may have some
inefficiencies and things that aren't structured well for C++.

Game support notes:
- PC Collection title screen goes a bit fast and some sounds get stuck (timing issue?)
- Wanwan has no PCM sample support, and seems to crackle on dialog sfx (same timing issue?)
*/

#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <core/savestate.h>
#include <core/timing.h>

namespace Sound
{

// Output format. The libretro frontend consumes exactly one video frame of audio
// per retro_run, so the engine's smoothing window is one frame long. A frame is a
// fixed 800 samples, and the rate follows from the frame rate: 48000 Hz at 60 Hz,
// about 47861 Hz at the hardware's 59.8261 Hz (see output_sample_rate).
constexpr static int SAMPLES_PER_FRAME = 800;
constexpr static int TARGET_BUFFER_SIZE = SAMPLES_PER_FRAME;

inline double output_sample_rate()
{
	return SAMPLES_PER_FRAME * Timing::frame_rate();
}

// Time reference to smooth out audio timing at larger buffer sizes. Assumes consistent CPU timing.
// Ideally should be a multiple of the video framerate for frame-dependent sound events to sync well.
constexpr static int TIMEREF_FREQUENCY = 240;

// Output fades in from silence over this many milliseconds when the engine first starts.
constexpr static int FADE_IN_MS = 20;

// Audio synthesis parameters in loopysound.h.

// Size of the Loopy sound ROM (LSI352). The synth masks every ROM read into a
// power-of-two window sized from whatever it is handed, so a wrong-size file is
// memory-safe but silently synthesizes garbage - hence the caller checks first.
constexpr static int SOUND_ROM_SIZE = 0x80000;

void initialize(std::vector<uint8_t>& sound_rom);
void shutdown();

constexpr static int CTRL_START = 0x04080000;
constexpr static int CTRL_END = 0x040A0000;

uint8_t ctrl_read8(uint32_t addr);
uint16_t ctrl_read16(uint32_t addr);
uint32_t ctrl_read32(uint32_t addr);
void ctrl_write8(uint32_t addr, uint8_t value);
void ctrl_write16(uint32_t addr, uint16_t value);
void ctrl_write32(uint32_t addr, uint32_t value);

void midi_byte_in(uint8_t value);

// Generate stereo_frames frames (2x int16 samples each) of output.
// Called once per emulated frame by the libretro glue.
void render(int16_t* output, uint32_t stereo_frames);

// Final mix level (headroom) of the synth engine; see MIX_LEVEL in loopysound.h
void set_mix_level(float level);

void wav_queue(const std::filesystem::path& path, float volume);
void wav_stop();

void save_state(SaveState::Snapshot& ss);
void load_state(SaveState::Snapshot& ss);

// Call after loading a state made with a different sound ROM
void reload_instruments();

}  // namespace Sound
