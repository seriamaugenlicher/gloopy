#pragma once
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

//Paths reach the core from the frontend as UTF-8. On Windows a path held in a
//std::string is read in the ANSI code page, so a folder name outside it (a Japanese
//user name, say) cannot be opened. Every path from the frontend goes through these.
namespace Common
{

inline std::filesystem::path u8_path(const std::string& utf8)
{
	return std::filesystem::u8path(utf8);
}

//For log lines: path::string() can throw on Windows when a name has no ANSI form
inline std::string path_u8(const std::filesystem::path& path)
{
	auto u8 = path.u8string();
	return std::string(u8.begin(), u8.end());
}

inline FILE* fopen_u8(const std::string& utf8, const char* mode)
{
#ifdef _WIN32
	std::wstring wide_mode(mode, mode + strlen(mode));
	return _wfopen(u8_path(utf8).c_str(), wide_mode.c_str());
#else
	return fopen(utf8.c_str(), mode);
#endif
}

}  // namespace Common
