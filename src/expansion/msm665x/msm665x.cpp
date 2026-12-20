#include "msm665x.h"

#include <cmath>

#include <algorithm>
#include <filesystem>

#include "common/u8path.h"
#include "log/log.h"
#include "sound/sound.h"

#define WAV_MIX_SCALE 0.8

// The expansion chip is offered to every cart, and stays inert unless the game
// actually drives it. Only Wanwan does - in either of its two releases, whose
// header checksums (at ROM offset 8) are:
//
//   D90FE762  Wanwan Aijou Monogatari
//   B5BE48D7  Puppy Love Story (the English translation, v1.0)
//
// Upstream could restrict the chip to that list, but never did, and matching on
// it would be the more fragile choice: a revision, a re-dump, or a future
// translation carries a checksum we do not know, and would silently lose its
// audio. Nothing else is lost by leaving the chip present - a game that never
// writes to it never hears from it.

namespace fs = std::filesystem;
namespace Expansion::MSM665X
{

bool enabled = false;
bool is_enabled()
{
	return enabled;
}

std::vector<fs::path> wavs;

float computed_volume = 1;
uint8_t op_v = 0;
uint8_t op_s = 0;
uint8_t op_a = 0;
uint8_t vc_vl = 0;
uint8_t vc_rp = 0;
uint8_t vc_sm = 0;
uint8_t cmd_status = 0;

void enable()
{
	enabled = true;
}

void reset_params()
{
	computed_volume = 1;
	op_v = 0;
	op_s = 0;
	op_a = 0;
	vc_vl = 0;
	vc_rp = 0;
	vc_sm = 0;
}

void initialize(std::string rom_path_str)
{
	fs::path rom_path = Common::u8_path(rom_path_str);
	if (rom_path.has_parent_path())
	{
		rom_path = rom_path.parent_path();
	}
	else
	{
		rom_path = ".";
	}
	fs::path pcm_path = rom_path / "pcm";
	//error_code forms throughout: an unreadable folder must not throw into the frontend
	std::error_code ec;
	if (!fs::is_directory(pcm_path, ec)) return;
	Log::debug("[MSM665] found pcm path %s", Common::path_u8(pcm_path).c_str());

	for (auto it = fs::directory_iterator(pcm_path, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
	{
		const fs::directory_entry& dir_entry = *it;
		std::error_code file_ec;
		if (!dir_entry.is_regular_file(file_ec) || dir_entry.path().extension() != ".wav") continue;
		wavs.push_back(dir_entry.path());
	}
	std::sort(wavs.begin(), wavs.end());

	if (wavs.empty()) return;
	reset_params();
}

void shutdown()
{
	if (!enabled || wavs.empty()) return;
	wavs.clear();
	enabled = false;
}

void option_set(uint8_t data)
{
	op_v |= data & 0x1;
	op_s |= (data >> 2) & 0x1;
	op_a |= (data >> 3) & 0x1;
	computed_volume = (op_v ? 0.5f : 1.0f) * powf(0.5f, (float)vc_vl);

	Log::debug(
		"[MSM665] Option set VOL=%s STANDBY=%s AOUT=%s", op_v ? "HALF" : "FULL", op_s ? "N" : "Y", op_a ? "DAC" : "LPF"
	);
	if (!op_s)
	{
		Log::warn("[MSM665] Standby not implemented");
	}
}

void voice_control(uint8_t data)
{
	static const char* const VOLUME_STRS[] = {"0dB", "-6dB", "-12dB", "-18dB"};
	static const char* const REPEAT_STRS[] = {"1", "2", "4", "INF"};

	vc_vl = data & 0x3;
	vc_rp = (data >> 2) & 0x3;
	vc_sm = (data >> 4) & 0x1;

	computed_volume = (op_v ? 0.5f : 1.0f) * powf(0.5f, (float)vc_vl);
	Log::debug(
		"[MSM665] Voice control set VOL=%s REPEAT=%s SMOOTH=%s", VOLUME_STRS[vc_vl], REPEAT_STRS[vc_rp],
		vc_sm ? "Y" : "N"
	);
	if (vc_rp || vc_sm)
	{
		Log::warn("[MSM665] repeat/smooth not implemented");
	}
}

void write8(uint32_t addr, uint8_t value)
{
	if (!enabled) return;
	if (addr >> 16 != 0x040A) return;

	uint8_t data = value & 0x7F;

	if (!data)
	{
		reset_params();
		return;
	}

	if (cmd_status == 0)
	{
		uint8_t ctype = data >> 5;
		switch (ctype)
		{
		case 0:
			option_set(data);
			break;
		case 3:
			voice_control(data);
			// get ready for play
			cmd_status = 3;
			break;
		}
	}
	else if (cmd_status == 3)
	{
		cmd_status = 0;
		if (data > 0)
		{
			// OKI sounds are 1-indexed
			int index = data - 1;
			if (index >= 0 && index < wavs.size())
			{
				Log::debug("[MSM665] Play sample %d", data);
				Sound::wav_queue(wavs[index], computed_volume * WAV_MIX_SCALE);
			}
			else
			{
				Log::warn("[MSM665] Sample %d out of range [1-%u]", data, (unsigned)wavs.size());
			}
		}
		else
		{
			Log::debug("[MSM665] Stop");
			Sound::wav_stop();
		}
	}
}

void save_state(SaveState::Snapshot& ss)
{
	ss.begin_section(SaveState::fourcc("M665"));
	ss.write(computed_volume);
	ss.write(op_v);
	ss.write(op_s);
	ss.write(op_a);
	ss.write(vc_vl);
	ss.write(vc_rp);
	ss.write(vc_sm);
	ss.write(cmd_status);
}

void load_state(SaveState::Snapshot& ss)
{
	ss.expect_section(SaveState::fourcc("M665"));
	ss.read(computed_volume);
	ss.read(op_v);
	ss.read(op_s);
	ss.read(op_a);
	ss.read(vc_vl);
	ss.read(vc_rp);
	ss.read(vc_sm);
	ss.read(cmd_status);
}

}  // namespace Expansion::MSM665X