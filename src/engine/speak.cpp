#include "engine.h"

namespace piper_sapi::engine {

// Stub: speaks nothing yet. Task 6 replaces this with the fragment plan executed against the host.
STDMETHODIMP CPiperEngine::Speak(DWORD, REFGUID, const WAVEFORMATEX*, const SPVTEXTFRAG*, ISpTTSEngineSite*) { return S_OK; }

} // namespace piper_sapi::engine
