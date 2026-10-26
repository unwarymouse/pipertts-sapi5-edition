#pragma once
#include <windows.h>
#include <string>

namespace piper_sapi::settings {

// The Get more voices dialog (IDD_DOWNLOAD, spec 3.3), modal to `parent`: the Piper voice catalogue from Hugging Face,
// filtered by language, each voice's model card, and downloads into `voices_dir`. True when a voice was downloaded;
// `downloaded_id` is then its slug (the file stem in voices_dir), the last one when several were.
bool show_download_dialog(HWND parent, const std::wstring& voices_dir, std::wstring& downloaded_id);

} // namespace piper_sapi::settings
