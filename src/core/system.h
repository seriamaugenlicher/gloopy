#pragma once
#include "core/config.h"
#include "core/savestate.h"

namespace System
{

//CRC-32 of the console's own BIOS files
constexpr uint32_t ORIGINAL_BIOS_CRC = 0x8C57FF9F;
constexpr uint32_t ORIGINAL_SOUND_BIOS_CRC = 0x8F51FA17;

void initialize(Config::SystemInfo& config);
void shutdown(Config::SystemInfo& config);

void run();

uint16_t* get_display_output();

//In-memory savestates for the libretro frontend
void save_state(SaveState::Snapshot& ss);
bool load_state(SaveState::Snapshot& ss);

//CRC-32 of the BIOS in use. Loading a state can change it: see load_state
uint32_t get_bios_crc();

}