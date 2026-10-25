# Vendored single-header libraries

| File | Project | Version | License | Source |
|---|---|---|---|---|
| doctest.h | doctest | 2.4.11 | MIT | https://raw.githubusercontent.com/doctest/doctest/v2.4.11/doctest/doctest.h |
| json.hpp | nlohmann/json | 3.11.2 | MIT | third_party/piper1-gpl/libpiper/include/json.hpp (the copy libpiper itself uses) |

`python build.py fetch` downloads/copies them; their SHA-256 is printed on first fetch and recorded here:
- doctest.h: 44faa038e9c3f9728efbda143748d01124ea0a27f4bf78f35a15d8fab2e039fb
- json.hpp: 665fa14b8af3837966949e8eb0052d583e2ac105d3438baba9951785512cf921

Both hashes are of the files with LF line endings (byte-identical to upstream, and the form git stores).
A clone or checkout made with `core.autocrlf=true` has CRLF line endings and other hashes: the first
fetch printed `2dd8db723cff3e44198e14d6038ea6443dc6171a564bb82cd6ee81f0edc316e5` for json.hpp copied
from such a clone of piper1-gpl.
