#pragma once
#include <windows.h>
#include <string>

namespace piper_sapi {
std::wstring module_directory(HMODULE module);   // folder containing the module, no trailing backslash
std::wstring parent_directory(const std::wstring& path);
std::wstring join_path(const std::wstring& a, const std::wstring& b);
std::wstring local_app_data_dir();               // %LOCALAPPDATA%, or %TEMP% if unset
bool ensure_directory(const std::wstring& dir);  // creates missing parents; true if it exists afterwards
bool file_exists(const std::wstring& path);
bool directory_exists(const std::wstring& path);
// What libpiper can open: its paths go through the ANSI code page. Returns the path encoded in CP_ACP when
// every character survives, else the 8.3 short form (needs the file to exist), else the lossy CP_ACP form.
std::string path_for_libpiper(const std::wstring& path);
// Named-pipe name for a voice: \\.\pipe\PiperTTS.SAPI.<session-id>.<slug>, slug = voice id with every
// character outside [A-Za-z0-9._-] replaced by '_'.
std::wstring pipe_name_for_voice(const std::wstring& voice_id);
std::wstring sanitize_voice_id(const std::wstring& voice_id);
}
