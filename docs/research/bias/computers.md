# Computers bias: research notes

File: `data/bias/computers.json` (name `computers`, title "Computers", version 1, `patterns` empty).
Researched 2026-10-31 for branch v1.3-bias.

**Counts:** 392 terms (341 with an all-lowercase `from`, 51 exact-case), 48 units, 82 terms carry a `note`.

| Group | Terms |
|---|---|
| hardware | 72 |
| storage and file systems | 10 |
| software and programming | 117 |
| files and formats | 36 |
| web and cloud | 22 |
| networking (protocols, standards, common IP addresses) | 43 |
| operating systems, Windows, keys | 30 |
| security | 20 |
| gaming and chat | 21 |
| AI | 11 |
| screen readers and accessibility | 10 |

## 1. Method

1. Candidates came from three lists (sources below), from the brief's scope list, and from what working
   programmers and IT people say aloud.
2. Every reading was **measured, not guessed**. The voice's front end was driven directly: the project's own
   `third_party/libpiper/bin/piper.dll` with `voices/en_GB-northern_english_male-medium.onnx` (espeak voice
   `en-gb-x-rp`), reading the phonemes from each audio chunk. All 461 distinct replacement strings were
   also run through the `piper-tts` 1.4.2 Python package's espeak-ng: identical to the product for en-GB
   (ignoring stress marks), and for en-US none is read as the article "a" or split into two sentences (only
   regional vowels and flaps differ). So each respelling is known to *sound* as intended at phoneme level;
   nothing was listened to by ear. The measuring scripts were scratch files and are not committed.
3. The voice's own reading of every `from` was compared with its `to`. **278 terms change the current
   reading** in at least one casing (as written, upper case, capitalised). **114 are insurance only**: espeak-ng
   already says them that way (it letter-spells most all-caps acronyms by itself: `CPU`, `API`, `HDMI`...).
   They are kept because the README asks for them and because another front end or voice could differ.
   Where the bias earns its keep: misread acronyms (`AWS`, `ORM`, `IDE`, `UX`, `CLI`), plurals, digit-plus-letter
   forms (`1080p` comes out "one thousand and eighty p"), dotted numbers (`802.11`, `192.168.1.1`), word
   readings (`json`, `sudo`, `chmod`, `kubectl`), and units.

## 2. Two voice behaviours that affect every bias file

### 2a. A spelled letter A is read as the article

espeak-ng reads a spaced capital **A** followed by more text as the article "a" (schwa), not as the letter name.
Measured (en-GB; en-US is the same):

| Text given to the voice | Phonemes | Heard as |
|---|---|---|
| `A P I` | `ɐ pˈiːʲ ˈaɪ` | "uh P I" (wrong) |
| `A I` | `ɐɹ ˈaɪ` | "uh-r I" (wrong) |
| `N V D A reads text.` | `... ɐ ɹˈiːdz tˈɛkst` | "N V D uh reads text" (wrong) |
| `N V D A.` | `... ˈeɪ.` | right only when a full stop follows |
| `ay P I` | `ˈaɪ pˈiːʲ ˈaɪ` | "eye P I" (wrong) |
| `A-P-I` | `ˈeɪpˈiːʲˈaɪ` | right, but run together |
| **`eh P I`** | `ˈeɪ pˈiːʲ ˈaɪ` | **right in every position** |
| `API` (unspaced) | `ˌeɪpˌiːʲˈaɪ` | right (the voice does this by itself) |

All 25 other capital letters were checked in first, middle and last position and are fine (`I` is a little
unstressed but still says "eye"). The project's own sample (`NVDA` becomes `N V D A`, in the product README
and the unit tests) would be spoken "N V D uh ..." whenever text follows it.

**What this file does:** it follows the README's new rule: the letter A inside a spoken form is a standalone
capital `A` (46 entries, for example `A P I`, `N V D A`, `A W S`, `triple A`), and the loader
turns it into `eh`, which the measurements above show is right in every position. **Check:** when this was written
`src/common/bias.cpp` did not yet do that mapping (it copies `to` as it stands), so until it does, those 46
entries are spoken with the article "uh". A test that every `A` in a loaded `to` becomes `eh` would catch it.

### 2b. The plural s of an acronym is usually dropped

Measured (en-GB; en-US is the same): `CPUs`, `GPUs`, `SSDs`, `HDDs`, `LCDs`, `LEDs`, `PDFs`, `DLLs`, `GUIs`, `SDKs`,
`PCs`, `IDs`, `VMs`, `DBs`, `CDs`, `DVDs`, `JPEGs`, `GIFs`, `CVEs`, `NICs`, `LLMs`, `NPCs` are all spoken in the
**singular**. Lower-case forms are worse ("cpus" comes out "C P us"). An apostrophe without spaces does not help
(`CPU's` is also singular). A few keep the s (`APIs`, `URLs`, `UUIDs`, `SSIDs`, `AIs`). Only spelled letters carry
it: `C P U's` is right.

**What this file does:** 44 plural entries for the common ones (`cpus` to `C P U's`; exact-case where the
lower-case form would clash: `IDs`, `VMs`, `DBs`, `CDs`, `IPs`). Because a lower-case `from` matches every
casing, one entry fixes `CPUs`, `cpus` and `Cpus`.
**Suggestion for the lead:** an engine rule would serve all six files at once: after a whole-word match of a
term, if the next character is a lower-case `s` followed by a non-letter, speak `to` plus `'s` (spelled) or `to`
plus `s` (word). Then the plural entries could be deleted. Today every bias file needs its own.

## 3. Reading conventions used

- **Spell** capital letters separated by single spaces (`C P U`, `H T T P S`; the letter A is a capital `A`, see
  2a); a plural as `C P U's` (35 entries have an apostrophe in `to`; `tools/check_bias.py` accepts apostrophes).
- **Word** when the field says a word (`ram`, `rom`, `lan`, `wan`, `nat`, `mac`, `hud`, `crud`, `rest`, `dom`,
  `jaws`, `nan`), written lowercase.
- **Respell** only where the field's word differs from the spelling, using syllables the voice was seen to
  render correctly (list at the end of section 5). Hyphens inside respellings are avoided: the voice stresses each
  part of `jay-son` separately and turns `goo-id` into "goo-eye-dee".
- **Expand** when the field says the long form: `a11y` accessibility, `i18n` internationalization, `l10n`
  localization, `g11n` globalization, `k8s` kubernetes, `stdin` standard in, `mkdir` make directory, `esc`
  escape, `ctrl+alt+del` control alt delete, `ng+` new game plus.
- **Numbers** are words in every `to` (`H two sixty four`, `eight oh two dot eleven`). Common IP addresses are read
  in the groups network people use (`one ninety two dot one sixty eight dot one dot one`).
- **Case policy.** A `from` with no uppercase letter matches every casing, so it is used only when no other casing
  is an ordinary word or a name that would be harmed. Everything else is exact-case (51 entries), for example
  `LED`, `IT`, `ML`, `AI`, `APU`, `URI`, `BIOS`, `RAM`, `UPS`, `OOP`, `PoE`, `NaN`. Where two meanings share one
  reading, the note says so (`OP`, `FPS`, `UPS`).
- **Units** (48): written after a number. The voice alone says `5000mAh` as "five thousand M R", `144Hz` as
  "one hundred and forty four H Z", `5 GiB` as "five G B", `12px` as "twelve P X", `10 MB/s` as "ten M B slash S".

## 4. Sources

Candidate lists and coverage:
- https://en.wikipedia.org/wiki/List_of_computing_and_IT_abbreviations (read in three chunks, about 1,000 entries)
- https://developer.mozilla.org/en-US/docs/Glossary (MDN glossary index, web terms)
- https://en.wikipedia.org/wiki/Glossary_of_video_game_terms (first 100,000 characters: AFK, AoE, DLC, DPS, NPC, ...)

Pronunciation evidence:
- SQL: https://en.wikipedia.org/wiki/SQL (lead gives S-Q-L and "sequel"; ISO declared S-Q-L official; many database
  professionals including Chamberlin say sequel); https://learnsql.com/blog/sql-or-sequel/ ;
  https://www.dbvis.com/thetable/sql-or-sequel ; https://tableplus.com/blog/2018/03/how-to-pronounce-SQL-properly.html
- MySQL (manual says My Ess Que Ell): https://web.mit.edu/mysql/src/mysql-4.0.12/Docs/manual.html
- PostgreSQL (FAQ says Post-Gres-Q-L): https://www.postgresql.org/message-id/25479.1143507599%40sss.pgh.pa.us
- GIF: https://en.wikipedia.org/wiki/GIF ; survey figures (about 65 % hard g) at
  https://www.entrepreneur.com/article/296674 and
  https://mentalfloss.com/article/502434/how-do-you-pronounce-gif-it-probably-depends-where-youre ;
  https://meyerweb.com/eric/thoughts/2016/11/08/results-of-the-gif-survey/
- regex (hard g listed first in Wiktionary): https://kiwix.lema.org/wiktionary_en_all_maxi_2024-01/A/regex ;
  https://en.wikipedia.org/wiki/Regular_expression (gives none)
- GUID (informal only): https://forums.anandtech.com/threads/guid-pronounced-goo-id-or-gwid.1561408 ;
  https://en.wikipedia.org/wiki/Universally_unique_identifier (gives none)
- GUI (GOO-ee or G-U-I): https://en.wikipedia.org/wiki/Graphical_user_interface
- JSON (ECMA-404: Jason): https://en.wikipedia.org/wiki/JSON
- YAML (rhymes with camel): https://en.wikipedia.org/wiki/YAML ; https://yaml.org/spec/1.1/index.html
- PNG (spec says ping): https://www.w3.org/TR/png-3/ section 2
- JWT (RFC says jot): https://www.rfc-editor.org/rfc/rfc7519 section 1
- CSRF (sea-surf): https://en.wikipedia.org/wiki/Cross-site_request_forgery
- WCAG (wuh-cag): https://www.w3.org/2001/Talks/1219-WSAS-tech/slide2-1.html
- Qt (cute): https://en.wikipedia.org/wiki/Qt_(software)
- BIOS (BY-oss): https://en.wikipedia.org/wiki/BIOS
- ASCII (AS-kee): https://en.wikipedia.org/wiki/ASCII ; Jargon File entry https://techfak.uni-bielefeld.de/~joern/jargon/ASCII.HTML
- nginx (engine-x): https://en.wikipedia.org/wiki/Nginx ; CIDR (cider): https://en.wikipedia.org/wiki/Classless_Inter-Domain_Routing
- POSIX: https://en.wikipedia.org/wiki/POSIX ; sudo (soo-doo or soo-doh): https://en.wikipedia.org/wiki/Sudo
- IIFE (iffy): https://en.wikipedia.org/wiki/Immediately_invoked_function_expression ;
  IEEE (I triple E): https://en.wikipedia.org/wiki/IEEE
- kubectl (no official reading; several in use): https://opensource.com/article/18/12/kubectl-definitive-pronunciation-guide ;
  https://enterprisersproject.com/kubernetes-glossary
- SCSI, sudo (informal): https://forums.freebsd.org/threads/how-do-you-say-words-with-different-pronounciations.6638/
- Godot (three readings, no official one): https://en.wikipedia.org/wiki/Godot_(game_engine) ;
  https://forum.godotengine.org/t/what-is-the-proper-way-to-say-godot/33076
- Checked and found silent on pronunciation: https://en.wikipedia.org/wiki/SATA , https://en.wikipedia.org/wiki/TOML ,
  https://en.wikipedia.org/wiki/WAI-ARIA , https://www.sqlite.org/faq.html , https://www.sudo.ws/about/history/ ,
  https://developer.mozilla.org/en-US/docs/Glossary/IIFE , https://docs.godotengine.org/en/stable/about/faq.html

Project files read: `data/bias/README.md`; `docs/superpowers/specs/2026-10-25-piper-sapi5-voice-design.md` section 3.4a;
`src/common/text_rules.cpp` (whole-word rule, number rule, known top-level domains for the link step, default
swear list); `tests/unit/test_text_rules.cpp` (the project's own sample maps `sapi 5` to `sappy five`);
`voices/en_GB-northern_english_male-medium.onnx.json` (espeak voice `en-gb-x-rp`).
No page contained instructions aimed at the researcher; nothing was downloaded or run from the web.

## 5. Ambiguous terms and how they were resolved

| Term | Readings in use | Chosen | Why |
|---|---|---|---|
| SQL | sequel; S Q L | `sequel` | The brief and README say sequel; Microsoft and SQL Server people say it; ISO and the MySQL, PostgreSQL and SQLite communities say S Q L. **Hardest call.** The family follows each product's own reading: `mysql` my S Q L, `postgresql` post gress Q L, `sqlite` S Q lite, `t-sql` T sequel, `pl/sql` P L sequel, `nosql` no sequel, `sqli` sequel injection. |
| GIF | gif (hard g); jif | `gif` | About 65 % hard g in the developer survey; Merriam-Webster and Oxford list hard g first; the voice already says it. Entry kept as a visible decision. |
| regex | reg-ex; rej-ex | `reggex` | Wiktionary lists hard g first and the brief says reg-ex. Respelled `reggex` because `reg-ex` and `reg ex` both come out soft ("redge"). Same trick in `regedit` (`reggedit`) and the unit `GiB` (`ghibibyte`: plain `gibibyte` comes out "jibibyte"). |
| GUID | goo-id; gwid; G U I D | `gooid` | Most common in the informal sources; the voice's own reading of GUID is already goo-id. |
| JSON | Jason | `jayson` | ECMA-404. The voice's own reading is "jay-SAWN", and the README's `jay-son` comes out "jay-SUN" with both parts stressed; `jayson` gives the schwa. |
| ASCII | AS-kee | `ascii` | The voice already says /ˈæskɪ/. A respelling such as "ass-key" was avoided on purpose: the swear filter runs after the bias and would bleep a whole-word `ass` if a user added it. |
| BIOS | BY-oss | `bye oss`, exact-case `BIOS` | Lower-case `bios` is also the plural of bio, which the voice reads correctly. |
| UEFI | U E F I; yoo-fee | `U E F I` | Spelled is the common reading; the voice already does this. |
| SATA | say-ta; sat-uh | `sayta` | The voice says "sah-ta", which is neither. No authority found; community usage. |
| CSRF | sea-surf; C S R F | `sea surf` | Wikipedia's lead says "sometimes pronounced sea-surf". Both are common; this is the field's spoken form. |
| ARIA | AH-ree-uh; AIR-ee-uh | `ahria` | No authoritative source found. The voice says "AIR-ee-uh". **Deliberate exception to rule 4:** `aria` is also an ordinary word, but the voice misreads that word too, so the entry fixes both. Lower-case `from` was needed because HTML attributes are lower case (`aria-label`). Reviewer to confirm. |
| WCAG | wuh-cag; W C A G | `wuh cag` | W3C's own 1999 slide. |
| SAPI | sappy; S A P I | `sappy` | The brief, and the project's own test (`sapi 5` to `sappy five`). The voice already says "sappy". `sapi5` added because the glued digit stops the `sapi` match. |
| NVDA | N V D A | `N V D A` | Everyone spells it; the loader's A rule (2a) makes the last letter say "ay". |
| UAC | U A C; you-ack | `U A C` | Spelled is safe for both. |
| ACL | A C L; ackle | `A C L` | Cisco people say ackle, Unix people spell it; spelled is safe. |
| TUI | tooey; T U I | `tooey` | Parallel to gooey; no authority. |
| JS, TS | J S, T S; javascript, typescript | spelled | `TS` also means transport stream and time series; spelling is neutral. |
| SoC, SOC | S O C; sock | `SoC` only | All-caps `SOC` is the security operations centre ("sock") as often as the chip. Left alone. |
| DoS, DOS, DDoS | doss; D O S | `doss`, `dee doss` | Same reading for disk operating system and denial of service. `dos` lower case is Spanish for two, so only `DoS` and `DOS` are used. |
| Cmd, CMD, cmd | command (Mac key); C M D (Windows) | `Cmd` is command, `CMD` is C M D, `cmd` left alone | Lower-case `cmd` stays the voice's "C M D". |
| vi | V I (editor); Roman six | `vi` | The voice reads lower-case `vi` as "Roman six". Also catches the name Vi; rarer. |
| IT | I T | exact-case `IT` | It is the pronoun in lower case. |
| AAA | triple A | `triple A` | Game tier, battery size and credit rating are all "triple A". |
| kubectl | cube control; cube C T L; cube cuddle | `cube control` | The most widely given; the other two are spelled or joking variants. |
| sudo | soo-doo; soo-doh | `soo doo` | Wikipedia lists both; soo-doo is the reading usually credited to the sudo maintainers (not verified at the project's own site). |
| Godot | GOD-oh; guh-DOH; GOH-dot | not included | Three readings, and the project says say it as you like. |

Respellings and what they sound like: `jayson` JAY-sun, `yammel` YAM-ul, `tommel` TOM-ul, `gooey` GOO-ee, `gooid`
GOO-id, `tooey` TOO-ee, `sequel` SEE-kwul, `reggex` REG-eks, `bye oss` BY-oss, `sayta` SAY-tuh, `sooza` SOO-zuh,
`ahria` AH-ree-uh, `wuh cag` wuh-KAG, `kooda` KOO-duh, `cider` SY-der, `veet` veet, `pozix` POZ-iks, `onyx` ON-iks,
`sea surf`, `jot`, `ping`, `jay peg`, `iffy`, `cute`, `eh` AY.

## 6. Terms deliberately excluded, and why

- **Ordinary English words** (never as `from`): `win` (so no `Win`), `ping`, `lag`, `nerf`, `buff`, `net`, `bit`,
  `byte`, `cloud`, `cache`, `cookie`, `kernel`, `shell`, `bash`, `patch`, `root`, `mount`, `pipe`, `stack`, `heap`,
  `queue`, `thread`, `socket`, `port`, `packet`, `router`, `switch`, `bridge`, `host`, `domain`, `token`, `hash`,
  `key`, `bug`, `fork`, `branch`, `commit`, `merge`, `push`, `pull`, `clone`, `boot`, `mod`, `app`, `dev`, `repo`,
  `config`. Also lower-case `ram`, `rom`, `led`, `it`, `id`, `dram`, `pin`, `hid`, `oop`, `ad`, `av`, `asp`,
  `bios`, `ides`, `exes`, `dos`, `nan`, `poe`, `ai`, `uri`, `apu` (the acronym forms are exact-case entries).
  `aria` is the one exception, see section 5.
- **Single letters**: `C`, `R`, `D`, `V`, `X` (language and system names). `W` is kept only as a unit key, which
  matches after a number.
- **Names the voice already reads as people say them**, so no entry: Linux, Ubuntu, Debian, Fedora, Nvidia, Ryzen,
  Radeon, GeForce, Xeon, Intel, AMD, ARM, GNU, GNOME, Raspberry Pi, Arduino, Xbox, iOS, Android, GitHub, GitLab,
  Reddit, Discord, Twitch, YouTube, Kubernetes, nginx, Django, Jupyter, TensorFlow.
- **Left out because the voice already reads them right and the brief did not name them** (about 120 were measured):
  HP, MP, XP, PvE, VR, V-Sync, G-Sync, DLSS, WPA2/3, SMTP, SFTP, NFS, ZFS, QUIC, DDR3/4/5, CRLF, MMORPG, GLHF, GGWP,
  NPU, TPU, USB-A and USB4, TTY, VoIP, PCIe, CMOS, QR, RGB, LTE, 4K/8K, 2D/3D, 4G/5G, DB, SAS, CD, TXT, DOCX, FLAC,
  EPUB, SHA, HMAC, MD5, SAML, LDAP, CIFS, WYSIWYG, MIME, ICANN, ANSI, LaTeX, ffmpeg, console names.
- **Contested with no clear field reading**: Godot, IaaS, ISA, ATA, TOS, DoH/DoT, LoRA, SOTA, GbE.
- **Cannot be written in the format**: `TL;DR` (semicolon), `x86_64` and any snake_case (underscore), `i++`, `&&`,
  paths, port numbers in running text.
- **Consumed by the web-link step before the bias runs**: `ASP.NET`, `VB.NET`, `Socket.io` end in a known
  top-level domain, so they become "link to asp dot net". `Node.js`, `Vue.js` and `Next.js` are not links; the
  voice reads them "node dot J S" and that was left alone.
- **Profanity and abbreviations of it** (`wtf`, `stfu`, ...) and everyday chat shorthand (`lol`, `brb`, `idk`, `tbh`,
  `imo`, `ty`) belong to Common or nowhere. Every word of every `to` was checked against the default swear list in
  `text_rules.cpp` and against a short list of milder words (a user could add them to that list): none present.
- **Other fields' units**: `dB`, `mm`, `cm`, `km`, `ml`, `mg` (engineering, common, medical).

## 7. Things the reviewer should check against the engine

1. **The loader's A rule** (2a, `bias.cpp` does not map `A` yet) and **dropped plural s** (2b: an engine rule
   would remove the need for 44 hand-written plurals in every file).
2. **Checked against the code that exists:** `tools/check_bias.py` passes with 0 errors (292 warnings, all the
   expected kinds: 289 all-lowercase or two-letter `from`s to review, and 3 entries whose `to` equals `from`:
   `ascii` and `gif` are recorded decisions, `gifs` really does add the plural s). `src/common/bias.cpp` accepts
   unit keys containing `/` (`KB/s`, `MB/s`, `GB/s`: "longest key that fits first") and the two micro signs
   (`µs` U+00B5, `μs` U+03BC), so those stay.
3. **Order units, terms:** the spec says units run before terms; `apply_bias` in `bias.cpp` still calls terms first.
   Only `fps`/`FPS` (a term and a unit) are affected: units first gives "60 frames per second", terms first
   "60 F P S". Both are fine to hear.
4. **Common is the base** (README, spec): 20 `from`s are also in `common.json` (for example `usb`, `url`, `gg`,
   `html`, `1080p`); the same reading nearly everywhere (`jpeg` has `jay-peg` there, `jay peg` here; `wifi` is
   `wifi` there), and the field's file wins. Left in on purpose: they cost nothing.
5. **Lower-case `from` matches every casing.** Reviewed one by one; the known side effects are `aria` (the word),
   `vi` (the name Vi) and `ide` (the fish). The 51 exact-case entries exist to avoid the others.
6. **Order of the other rules:** web links, then symbol runs, repeated letters, user replacements, **bias**,
   swear filter, long words, numbers. So `to` has no digits, and the swear filter sees the replaced text.
   `internationalization` is exactly 20 letters: the default long-word limit (20) keeps it, a lower limit would
   drop it. A `-` before a digit is a minus sign only after a space or at the start, so `UTF-8` and `GPT-4` are safe.
7. **Digit-by-digit numbers.** The number rule reads four or more digits one at a time ("eight zero eight zero"
   for 8080, ports, graphics card models). People say them in pairs. Not fixable per bias except one number at a
   time; worth a separate look.
8. 114 entries are insurance only (the voice already says them that way). Dropping them would shrink the file with
   no audible change today.

## 8. Counts

- Terms: 392 (hardware 72, storage and file systems 10, software and programming 117, files and formats 36, web and
  cloud 22, networking 43, operating systems/Windows/keys 30, security 20, gaming and chat 21, AI 11, screen
  readers and accessibility 10).
- Case: 341 all-lowercase `from`, 51 exact-case `from`.
- Units: 48 (KB, kB, MB, GB, TB, PB, KiB, MiB, GiB, TiB, Kb, Mb, Gb, bps, Kbps, kbps, Mbps, Gbps, KB/s, MB/s, GB/s,
  Hz, hz, kHz, KHz, MHz, mhz, GHz, ghz, ms, ns, µs, μs, fps, FPS, px, pt, dpi, DPI, ppi, PPI, bpp, W, Wh, mAh, nm,
  rpm, wpm).
- Entries with a `note`: 82. Entries with a standalone `A` in `to`: 46. Entries with an apostrophe in `to`: 35.
  Plural entries: 44.
- Changes the voice's reading: 278; insurance only: 114.
- `patterns`: none (`[]`).
