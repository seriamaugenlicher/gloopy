#include <cstring>
#include <memory>
#include "core/memory.h"

namespace Memory
{

//SH2 ignores bits 28-31, so the pagetable size can be reduced
//TODO: instead of reducing size, maybe make the pagetable more granular?
constexpr static int SH2_PAGETABLE_SIZE = (1 << 28) / 4096;

constexpr static int SH2_REGION_SIZE = 1 << 24;

struct State
{
	std::vector<uint8_t*> sh2_pagetable;

	uint8_t bios[BIOS_SIZE];
	uint8_t ram[RAM_SIZE];
};

//Allocated once and kept for the life of the core, so work RAM stays at one address
//across a reset: the frontend keeps the pointer retro_get_memory_data gave it
static std::unique_ptr<State> state_storage;
static State* state;

static void map_pagetable(std::vector<uint8_t*>& table, uint8_t* data, uint32_t start, uint32_t size)
{
	start >>= 12;
	size >>= 12;

	for (unsigned int i = 0; i < size; i++)
	{
		table[start + i] = data + (i << 12);
	}
}

void set_bios(const std::vector<uint8_t>& bios_rom)
{
	memcpy(state->bios, bios_rom.data(), BIOS_SIZE);
}

void initialize(std::vector<uint8_t>& bios_rom)
{
	if (!state_storage)
	{
		state_storage = std::make_unique<State>();
	}
	state = state_storage.get();
	memset(state->ram, 0, RAM_SIZE);

	set_bios(bios_rom);

	state->sh2_pagetable.resize(SH2_PAGETABLE_SIZE);
	std::fill(state->sh2_pagetable.begin(), state->sh2_pagetable.end(), nullptr);

	map_sh2_pagetable(state->bios, BIOS_START, BIOS_SIZE);

	//Mirror RAM to its entire region
	for (int i = 0; i < SH2_REGION_SIZE; i += RAM_SIZE)
	{
		map_sh2_pagetable(state->ram, RAM_START + i, RAM_SIZE);
	}

	//VRAM is mapped by the Video subproject
}

void shutdown()
{
	state = nullptr;
}

void map_sh2_pagetable(uint8_t* data, uint32_t start, uint32_t size)
{
	map_pagetable(state->sh2_pagetable, data, start, size);
}

uint8_t** get_sh2_pagetable()
{
	return state->sh2_pagetable.data();
}

void save_state(SaveState::Snapshot& ss)
{
	ss.begin_section(SaveState::fourcc("WRAM"));
	ss.write_blob(state->ram, RAM_SIZE);
}

void load_state(SaveState::Snapshot& ss)
{
	ss.expect_section(SaveState::fourcc("WRAM"));
	ss.read_blob(state->ram, RAM_SIZE);
}

}