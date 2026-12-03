#pragma once
#include <windows.h>
#include <string>
#include <string_view>

namespace piper_sapi {
std::wstring module_directory(HMODULE module);   // folder containing the module, no trailing backslash
std::wstring parent_directory(const std::wstring& path);
std::wstring join_path(const std::wstring& a, const std::wstring& b);
// A normalization bias dictionary (spec 3.4a, bias.h): <install_dir>\bias\<name>.json.
std::wstring bias_file(const std::wstring& install_dir, std::wstring_view name);
std::wstring local_app_data_dir();               // %LOCALAPPDATA%, or %TEMP% if unset
std::wstring program_data_dir();                 // %ProgramData% (FOLDERID_ProgramData), or C:\ProgramData if unknown
bool ensure_directory(const std::wstring& dir);  // creates missing parents; true if it exists afterwards
bool file_exists(const std::wstring& path);
bool directory_exists(const std::wstring& path);
// The voice to fall back on when neither the user's voice nor the token's default is installed (spec 3.6, 1.7): the
// id (the file name without ".onnx") of the first file "<id>.onnx" in the folder that has its "<id>.onnx.json" beside
// it, in ordinal order without regard to case; empty when there is none.
std::wstring first_voice_id(const std::wstring& voices_dir);
// What libpiper can open: its paths go through the ANSI code page. Returns the path encoded in CP_ACP when
// every character survives, else the 8.3 short form (needs the file to exist), else the lossy CP_ACP form.
std::string path_for_libpiper(const std::wstring& path);
// The string form of this process's user SID (its token's TokenUser, "S-1-5-21-..."), read once; empty when it
// cannot be read.
std::wstring current_user_sid();
// Named-pipe name for a voice: \\.\pipe\PiperTTS.SAPI.<session-id>.<user-sid>.<slug>, slug = voice id with every
// character outside [A-Za-z0-9._-] replaced by '_'. Each account has its own hosts: the host that SYSTEM starts (NVDA on
// the secure desktop) or another user's never answers for this one (research 01, section 4.9). Empty when this
// process's user SID cannot be read: no name is shared by every account whose SID is unreadable (the host then exits
// 3, a client fails with "cannot determine the current user").
std::wstring pipe_name_for_voice(const std::wstring& voice_id);
std::wstring sanitize_voice_id(const std::wstring& voice_id);
// The slug is not one-to-one ("my voice" and "my_voice"): a client that finds another voice's host on
// pipe_name_for_voice moves to this name, which is that one with "." and voice_id_tag(voice_id) after it.
std::wstring alternate_pipe_name(const std::wstring& voice_id);
std::wstring voice_id_tag(const std::wstring& voice_id);   // 8 hex digits, FNV-1a of the id's UTF-16 code units
}
