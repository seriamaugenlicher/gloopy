#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <filesystem>

namespace fs = std::filesystem;

namespace Config
{

struct CartInfo
{
	std::vector<uint8_t> rom;
	std::vector<uint8_t> sram;
	std::string rom_path;

	bool is_loaded()
	{
		return !rom.empty();
	}
};

struct EmulatorOpts
{
	fs::path image_save_directory;
	int printer_image_type;
};

struct SystemInfo
{
	CartInfo cart;
	EmulatorOpts emulator;
	std::vector<uint8_t> bios_rom;
	//The BIOS not in use, if there is one, for save states made with it
	std::vector<uint8_t> other_bios_rom;
	std::vector<uint8_t> sound_rom;
};

}  // namespace Config