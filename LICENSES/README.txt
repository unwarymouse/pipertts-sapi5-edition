Piper TTS, SAPI 5 edition - third-party components

This product is distributed under the GNU General Public License v3 (GPL-3.0.txt) because it links
libpiper from OHF-Voice/piper1-gpl (piper1-gpl-LICENSE.txt), which embeds eSpeak NG (espeak-ng-COPYING.txt;
the Unicode data tables built into eSpeak NG come under espeak-ng-COPYING.UCD.txt, and its licence files
for other parts of its source are espeak-ng-COPYING.APACHE.txt and espeak-ng-COPYING.BSD2.txt).
It ships Microsoft's ONNX Runtime (onnxruntime-LICENSE.txt, MIT; the third-party components built into
onnxruntime.dll are listed in onnxruntime-ThirdPartyNotices.txt) and uses nlohmann/json
(nlohmann-json-LICENSE.txt, MIT).

Source code
-----------

The complete source code of this version of Piper TTS (the SAPI engine, the voice host, the settings
window, the installer script and the build script) is installed with it, in the "source" folder of the
install folder (normally C:\Program Files\Piper TTS\source\PiperTTS-Source-<version>.zip), and is
distributed with every binary release as PiperTTS-Source-<version>.zip beside the installer; a public
repository address will be added here when one exists. Its build script (build.py) fetches and builds
the exact sources of the components below:

- Piper (libpiper, which builds piper.dll): OHF-Voice/piper1-gpl v1.8.0, commit
  639388b6317fc4731e91d53da42aea68fd4166ff, https://github.com/OHF-Voice/piper1-gpl, built with the changes
  in patches/libpiper of this source (session and run options and a call that cancels a running synthesis,
  November 2026), which build.py applies before it builds piper.dll
- eSpeak NG, built into piper.dll, as libpiper's libpiper/CMakeLists.txt pins it: commit
  212928b394a96e8fd2096616bfd54e17845c48f6 (2025-03-22), https://github.com/espeak-ng/espeak-ng; its program
  and library are not changed, but its English dictionary (espeak-ng-data/en_dict) is compiled from eSpeak
  NG's dictionary sources (dictsource/en_*) at that commit with the changes in patches/espeak-ng of this
  source applied (the dictionary no longer says "roman" before a Roman numeral and no longer spells "VI",
  November 2026), which build.py applies before it compiles the dictionary with eSpeak NG's own program
- ONNX Runtime 1.22.0 (onnxruntime.dll, onnxruntime_providers_shared.dll), the official Windows x64 release:
  https://github.com/microsoft/onnxruntime/releases/tag/v1.22.0
- nlohmann/json 3.11.2 (a single header, json.hpp, compiled into the programs): https://github.com/nlohmann/json

The bundled voice "Northern English Male" (en_GB-northern_english_male-medium) is distributed with its
model card (voice-en_GB-northern_english_male-medium-MODEL_CARD.txt); its training data is licensed
CC-BY-SA 4.0. Voices downloaded through "Get more voices" each carry their own MODEL_CARD; some are
licensed for non-commercial use only - read the card shown in the download window.
