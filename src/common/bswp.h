#pragma once
#include <cstdint>

//Inline: the bus swaps every 16- and 32-bit access, and an out-of-line call per
//access (through the shared library's call table) cost more than the swap itself.
//Compilers turn both into a single byte-swap instruction.
namespace Common
{

inline uint16_t bswp16(uint16_t value)
{
	return (uint16_t)((value >> 8) | (value << 8));
}

inline uint32_t bswp32(uint32_t value)
{
	return (value >> 24) |
		(((value >> 16) & 0xFF) << 8) |
		(((value >> 8) & 0xFF) << 16) |
		(value << 24);
}

}
