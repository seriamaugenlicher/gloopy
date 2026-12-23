#pragma once
#include <cstdint>
#include <vector>

namespace Common
{

//CRC-32 with the zip/PNG polynomial
inline uint32_t crc32(const std::vector<uint8_t>& data)
{
	uint32_t table[256];
	for (uint32_t i = 0; i < 256; i++)
	{
		uint32_t c = i;
		for (int bit = 0; bit < 8; bit++)
		{
			c = (c >> 1) ^ ((c & 1) ? 0xEDB88320u : 0);
		}
		table[i] = c;
	}
	uint32_t crc = 0xFFFFFFFFu;
	for (uint8_t byte : data)
	{
		crc = table[(crc ^ byte) & 0xFF] ^ (crc >> 8);
	}
	return ~crc;
}

}  // namespace Common
