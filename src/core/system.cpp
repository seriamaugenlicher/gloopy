#include "core/system.h"

#include <expansion/expansion.h>
#include <input/input.h>
#include <log/log.h>
#include <sound/sound.h>
#include <video/video.h>
#include <printer/printer.h>

#include <common/crc32.h>

#include <exception>
#include <vector>

#include "core/cart.h"
#include "core/loopy_io.h"
#include "core/memory.h"
#include "core/savestate.h"
#include "core/sh2/peripherals/sh2_dmac.h"
#include "core/sh2/peripherals/sh2_intc.h"
#include "core/sh2/peripherals/sh2_ocpm.h"
#include "core/sh2/peripherals/sh2_pfc.h"
#include "core/sh2/peripherals/sh2_serial.h"
#include "core/sh2/peripherals/sh2_wdt.h"
#include "core/sh2/peripherals/sh2_timers.h"
#include "core/sh2/sh2.h"
#include "core/timing.h"

namespace System
{

//The BIOS images a save state can ask for: the one in use at power-on, then the other one
struct BiosImage
{
	uint32_t crc;
	std::vector<uint8_t> rom;
};
static std::vector<BiosImage> bios_images;
static uint32_t bios_crc;
static uint32_t sound_bios_crc;

void initialize(Config::SystemInfo& config)
{
	//Memory must initialize first
	Memory::initialize(config.bios_rom);
	bios_crc = Common::crc32(config.bios_rom);
	sound_bios_crc = Common::crc32(config.sound_rom);
	bios_images = {{bios_crc, config.bios_rom}};
	if (!config.other_bios_rom.empty())
	{
		bios_images.push_back({Common::crc32(config.other_bios_rom), config.other_bios_rom});
	}

	//Ensure that timing initializes before any CPUs
	Timing::initialize();

	//Initialize CPUs
	SH2::initialize();

	//Initialize core hardware
	Cart::initialize(config.cart);
	LoopyIO::initialize();

	//Initialize subprojects after everything else
	Input::initialize();
	Video::initialize();
	Sound::initialize(config.sound_rom);
	Expansion::initialize(config.cart);
	Printer::initialize(config);

	//Hook up connections between modules
	SH2::OCPM::Serial::set_tx_callback(0, &LoopyIO::serial0_tx);
	SH2::OCPM::Serial::set_tx_callback(1, &Sound::midi_byte_in);
}

void shutdown(Config::SystemInfo& config)
{
	//Shutdown all components in the reverse order they were initialized
	Printer::shutdown();
	Expansion::shutdown();
	Sound::shutdown();
	Video::shutdown();
	Input::shutdown();

	LoopyIO::shutdown();
	Cart::shutdown(config.cart);

	SH2::shutdown();

	Timing::shutdown();
	Memory::shutdown();
}

void run()
{
	//Run an entire frame of emulation, stopping when the VDP reaches VSYNC
	Video::start_frame();

	while (!Video::check_frame_end())
	{
		//TODO: if multiple cores are added, ensure that they are relatively synced

		//Calculate the smallest timeslice between all cores
		int64_t slice_length = (std::numeric_limits<int64_t>::max)();
		for (int i = 0; i < Timing::NUM_TIMERS; i++)
		{
			slice_length = std::min(slice_length, Timing::calc_slice_length(i));
		}

		//Run all cores, processing any scheduler events that happen for them
		for (int i = 0; i < Timing::NUM_TIMERS; i++)
		{
			Timing::process_slice(i, slice_length);
		}
	}
}

uint16_t* get_display_output()
{
	return Video::get_display_output();
}

constexpr static uint32_t SAVE_STATE_MAGIC = SaveState::fourcc("LMSE");

//Bumped whenever the layout changes; states of another version are rejected, except
//version 39, which only lacks the BIOS checksums and is taken to come from the
//original files
constexpr static uint32_t SAVE_STATE_VERSION = 40;
constexpr static uint32_t SAVE_STATE_VERSION_NO_BIOS = 39;

uint32_t get_bios_crc()
{
	return bios_crc;
}

void save_state(SaveState::Snapshot& ss)
{
	//Save states are only taken between frames (from the frontend event loop),
	//when no CPU timeslice is in progress
	ss.write(SAVE_STATE_MAGIC);
	ss.write(SAVE_STATE_VERSION);
	ss.write(bios_crc);
	ss.write(sound_bios_crc);

	Cart::save_state(ss);
	Memory::save_state(ss);
	SH2::save_state(ss);
	SH2::OCPM::save_state(ss);
	SH2::OCPM::INTC::save_state(ss);
	SH2::OCPM::DMAC::save_state(ss);
	SH2::OCPM::PFC::save_state(ss);
	SH2::OCPM::Serial::save_state(ss);
	SH2::OCPM::WDT::save_state(ss);
	SH2::OCPM::Timer::save_state(ss);
	Timing::save_state(ss);
	Video::save_state(ss);
	LoopyIO::save_state(ss);
	Sound::save_state(ss);
	Expansion::save_state(ss);
}

bool load_state(SaveState::Snapshot& ss)
{
	try
	{
		uint32_t magic, version;
		ss.read(magic);
		ss.read(version);
		if (magic != SAVE_STATE_MAGIC)
		{
			Log::error("[System] not a LoopyMSE save state");
			return false;
		}
		if (version != SAVE_STATE_VERSION && version != SAVE_STATE_VERSION_NO_BIOS)
		{
			Log::error("[System] save state version %d not supported", version);
			return false;
		}

		//The CPU and the stack usually point into the BIOS, so a state only runs with
		//the BIOS it was made with
		uint32_t state_bios_crc = ORIGINAL_BIOS_CRC;
		uint32_t state_sound_bios_crc = ORIGINAL_SOUND_BIOS_CRC;
		if (version != SAVE_STATE_VERSION_NO_BIOS)
		{
			ss.read(state_bios_crc);
			ss.read(state_sound_bios_crc);
		}
		const BiosImage* bios = nullptr;
		for (const auto& image : bios_images)
		{
			if (image.crc == state_bios_crc)
			{
				bios = &image;
				break;
			}
		}
		if (!bios)
		{
			ss.needs_other_bios = true;
			Log::error("[System] this save state was made with a BIOS that is not available (CRC-32 %08X)%s",
					   (unsigned)state_bios_crc,
					   state_bios_crc == ORIGINAL_BIOS_CRC ? ": it needs the original loopy_bios.bin" : "");
			return false;
		}

		//Cart is first: it verifies the state belongs to the loaded ROM before
		//any emulation state has been modified
		Cart::load_state(ss);
		if (bios->crc != bios_crc)
		{
			Log::info("[System] switching to the BIOS the save state was made with (CRC-32 %08X)", (unsigned)bios->crc);
			Memory::set_bios(bios->rom);
			bios_crc = bios->crc;
		}
		Memory::load_state(ss);
		SH2::load_state(ss);
		SH2::OCPM::load_state(ss);
		SH2::OCPM::INTC::load_state(ss);
		SH2::OCPM::DMAC::load_state(ss);
		SH2::OCPM::PFC::load_state(ss);
		SH2::OCPM::Serial::load_state(ss);
		SH2::OCPM::WDT::load_state(ss);
		SH2::OCPM::Timer::load_state(ss);
		Timing::load_state(ss);
		Video::load_state(ss);
		LoopyIO::load_state(ss);
		Sound::load_state(ss);
		if (state_sound_bios_crc != sound_bios_crc)
		{
			Sound::reload_instruments();
		}
		Expansion::load_state(ss);
	}
	catch (const std::exception& e)
	{
		Log::error("[System] error loading save state: %s", e.what());
		return false;
	}

	return true;
}

}  // namespace System