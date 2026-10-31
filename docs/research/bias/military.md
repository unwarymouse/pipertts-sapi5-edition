# Military bias: research notes

File: `data/bias/military.json` (`"name": "military"`, `"title": "Military"`, `"version": 1`), written to the rules in
`data/bias/README.md`. Researched 2026-10-31 on branch `v1.3-bias`.

## Counts

- **392 terms**, **33 units**, pattern `military_time` (no term for a time such as 0600, 1430, 0600Z, 0600 hrs; the unit `hrs` is there).
- `python tools/check_bias.py data/bias/military.json`: **0 errors, 76 warnings**, all expected: 24 two-letter `from`s
  (AO, AR, BG, BN, BX, BZ, CO, DZ, EW, Ft, HQ, LZ, MG, MP, OP, PT, PX, PZ, SP, TF, UA, VA, WO, XO) and 52 all-lowercase
  alphabetic `from`s (rank and unit tokens such as sgt, cpl, bde; reviewed below).
- 301 `from`s are exact-case (they contain an uppercase letter); 91 contain none and match any casing.
- 44 entries carry a `note`. 54 entries contain the letter A as a standalone capital A (the engine speaks it as "eh", README
  rule); 4 hyphenated respellings start with `eh-` (see Conventions).
- 77 entries are redundant (the voice already says the same thing, checked, see the redundant list); 315 change what the voice says.

| Group | Terms |
|---|---|
| Ranks: US Army | 33 |
| Ranks: AP-style and other forms with a full stop (Sgt., Lt., Col., Gen., Ret., Ft. ...) | 18 |
| Ranks: Marine Corps, Air Force, Navy, Coast Guard | 30 |
| Ranks: British and Commonwealth | 10 |
| Roles (CO, XO, NCO, NCOIC, OIC, PSG and plurals) | 9 |
| Services, commands, units, agencies | 58 |
| Operations and tactics | 73 |
| Personnel, training, pay, benefits (incl. VA) | 33 |
| Equipment and protective gear | 21 |
| Aviation and navy | 22 |
| Radio and message shorthand | 22 |
| Weapons and calibres | 40 |
| Plurals (IEDs, POWs, MREs ...) | 23 |
| **Total** | **392** |

Units (33): bn, cm, dB, ft, GHz, hr, hrs, kHz, kg, km, km/h, kph, kt, kts, lb, lbs, mi, MHz, min, mins, mm, mph, nm, NM, nmi,
rds, rnd, rnds, rpm, sec, secs, yd, yds.

## Sources

Read (page text came through the fetch tool's extraction; every entry was cross-checked against the researcher's own
knowledge of service usage; all pages were treated as data and none contained instructions):

1. Glossary of military abbreviations: https://en.wikipedia.org/wiki/Glossary_of_military_abbreviations (read in two parts, A
   to Z; heavy on armour programmes; used to confirm AAR, ACOG, AO, AWACS, CASEVAC, CONOPS, DEFCON, DFAC, FLIR, FRAGO, HIMARS, HMMWV, IED, IFF ...).
2. List of U.S. government and military acronyms: https://en.wikipedia.org/wiki/List_of_U.S._government_and_military_acronyms
   (A to Y; ranks, commands, operations, message shorthand BLUF, NLT, WILCO, BZ, ICW; CONUS "cone-us", CAC "cac",
   HMMWV "Humvee").
3. Military slang: https://en.wikipedia.org/wiki/Military_slang (background for SNAFU, FUBAR, BOHICA).
4. List of United States Marine Corps acronyms and expressions:
   https://en.wikipedia.org/wiki/List_of_United_States_Marine_Corps_acronyms_and_expressions (A to I; BAH is "bee ay aych").
5. List of U.S. Navy acronyms: https://en.wikipedia.org/wiki/List_of_U.S._Navy_acronyms (ranks, hull types; COB "cob" or
   "C-O-B", MCPON "Mick Pon", SWCC "swick", UA).
6. List of U.S. Air Force acronyms and expressions: https://en.wikipedia.org/wiki/List_of_U.S._Air_Force_acronyms_and_expressions
   (ranks; AAFES "A-Fees", SEAD "seed", AWACS, JSTARS, IFF).
7. Procedure word: https://en.wikipedia.org/wiki/Procedure_word (ACP 125 prowords ROGER, WILCO, OVER, OUT, SAY AGAIN: ordinary
   words, so no entries).
8. British Army other ranks rank insignia: https://en.wikipedia.org/wiki/British_Army_other_ranks_rank_insignia (WO1, WO2,
   SSgt, CSgt, Sgt, Cpl, LCpl, Pte, Gdsm, Tpr, SCpl, CoH, LCoH, LSgt).
9. Uniformed services pay grades of the United States:
   https://en.wikipedia.org/wiki/Uniformed_services_pay_grades_of_the_United_States (rank titles per grade; it prints no abbreviations).
10. Military rank abbreviations (all US services, military and AP/civilian forms): https://www.formsofaddress.info/military-rank-abbreviations/
11. Military titles (AP-style Lt. Gen., Sgt. 1st Class ...): https://styleguide.health.tamu.edu/military-titles/
12. Army ranks: https://www.army.mil/ranks/ (rank titles; abbreviations shown only for PV1, PV2, PFC, SPC, CPL).
13. Glossary of military acronyms (slang with pronunciations, MCPON "mick-pawn"): https://www.military.com/join-armed-forces/glossary-of-military-acronyms.html
14. VA MIRECC, "Military Speak from Operation Iraqi Freedom" (compiled from globalsecurity.org/military/ops/iraq-slang.htm and
    rivervet.com/glossary.htm): https://www.mirecc.va.gov/docs/visn6/9_Military_Speak_Lingo_Glossary_Vocabulary_Slang_OIF.pdf
    (TOC "tock", DFAC "dee-fak", CHU "choo", CSH "cash", SAPI "sappy", POG "pogue").
15. Al Jazeera, Glossary: US military jargon: https://www.aljazeera.com/news/2010/10/24/glossary-us-military-jargon (field
    reporting shorthand: ICW "in coordination with", IOT "in order to", NFI, NSTR, NFTR, PID, VBIED, KLE ...).
16. Military Spouse, spouse survival guide to military acronyms: https://www.militaryspouse.com/military-life/wtf-spouse-survival-guide-to-military-acronyms/
    (pay, benefits, admin: BAH, BAS, COLA, DEERS, LES, PCS, SGLI, TSP ...).
17. B2501 Airborne, Army lingo: https://b2501airborne.com/armylingo/ (Army acronyms; "Klick = slang for kilometer").

Not available (so not used): DoD Dictionary of Military and Associated Terms (jcs.mil 403; the irp.fas.org copy came down
truncated), NATO AAP-15 (jcs.mil 403), defense.gov insignia (403), marines.mil ranks (403), 365.military.com (expired
certificate; www.military.com worked). **No source states how FRAGO, WARNO, OPORD, OPFOR, OPSEC, COMSEC, HUMINT, SIGINT,
CASEVAC, CONOPS, DEFCON, GWOT, ISAF, SACEUR, HIMARS, FLIR, SCIF, TRADOC, MAGTF, ASVAB, DEROS, ROTC, MOLLE are said:**
those readings are the researcher's knowledge of service usage; please check them by ear.

Local tools used (read-only): the espeak-ng that ships with the installed NVDA (phoneme output for the voice name in
`voices/en_GB-northern_english_male-medium.onnx.json`, `en-gb-x-rp`), the LibreOffice Hunspell en_US/en_GB dictionaries,
`tools/check_bias.py`, and `src/common/bias.h/.cpp` (to model the engine).

## How the entries were checked

- Every `from` and every `to` was run through espeak-ng and the phonemes compared. The `to` strings were chosen so the voice
  says what the field says; 315 of the 392 entries change what the voice says (the other 77 repeat it).
- A model of `apply_bias_units`, `apply_bias_terms` and `rewrite_military_time` (the engine's order: units, terms, patterns;
  `src/common/bias.h`) was run on sample sentences (last section). It showed that the unit `rd` turns "3rd" and "33rd" into
  "3 rounds", so `rd` was dropped (`rds`, `rnd`, `rnds` stay).
- The dictionary was run over about 1.4 MB of ordinary English technical prose (the Python 3.10 language reference, the NVDA
  user guide, key commands and change log, the product README, a licence) to look for false hits. Only `lt` (in `__lt__`),
  `SIGINT`, `USA`, `CO` (this project's own README quoting the bias), `SP`/`PID` (identifiers) fired. The same scan showed
  that `NET` fires in `.NET`, so NET was dropped (see Excluded).
- The 52 alphabetic all-lowercase `from`s (they match any casing) were checked against the Hunspell dictionaries: none is an
  ordinary lowercase word (`capt`, `cpl` and `pvt` exist there only as abbreviations). The 29 of three letters or fewer are
  rank or unit tokens (adm, bde, bdr, cdr, cpl, cpo, cpt, csm, dod, gnr, lt, ltc, ltg, maj, mk, pfc, plt, pte, pvt, rsm, sfc, sgm,
  sgt, spc, spr, sqd, sqn, ssg, tpr).

## Reading conventions

1. **Spell** when the field says the letters: uppercase letters separated by spaces ("I E D", "U S M C", "N C O's", "U S A F",
   "triple A"). The letter A is written as a capital A, as the README now says: the engine speaks a standalone A as "eh",
   because espeak-ng reads a capital A that is followed by another letter as the article "uh" (A S A P comes out "uh S uh P",
   U S A F "U S uh-r F"). An A inside a hyphenated respelling is not a standalone A, so those start with `eh-` (see 2).
2. **Say as a word** when the field does: a lowercase respelling with a hyphen between syllables ("frag-oh", "dee-ross",
   "az-vab", "rot-see", "so-com", "tray-dock"). **Never "ay-"**: espeak-ng reads "ay-sap" as "eye-sap"; the start /ei/ is
   written `eh-` ("eh-sap", "eh-fees", "eh-wacks", "eh-cog": the only four entries that carry `eh`).
3. **Expand** when the long form is what is said or the shorthand is mostly written: ranks (sgt, lt, maj ...), AO, AOR, CAS,
   RTB, ROE, HQ, BN, ICW, IAW, IOT, WRT, NLT, POC, NFI, NSTR, GTG, ACK, WWII.
4. **Where letters or words would clash, the spelled form wins**, because it is right for every meaning (BCT, EOD, COB, COD,
   COP, MP, MG, SP, OP, AR, USA).
5. Plurals: a spelled acronym takes `'s` ("I E D's"), a word takes `s` ("sit reps", "frag-ohs").
6. Numbers are words ("M two forty nine"). Calibres and designators whose digits are glued to letters (M249, M203, HK416,
   AR15, AK47) are written out because the number rule leaves glued digits to espeak-ng, which says "M two hundred and forty
   nine". Hyphenated designators (F-16, A-10, B-52, C-130, KC-135, AH-64, E-5, O-3, W-2) need nothing: the number rule makes
   "-sixteen" and espeak-ng says "F sixteen" (checked).
7. Full-stop forms (AP style: "sgt.", "capt.", "maj.", "Col.", "Gen.", "Ret.", "Ft.") are separate entries so the stop is
   consumed; `bias.cpp` puts the stop back when it ends the piece. Multi-word titles need no entry because matching is per
   token ("Lt. Col.", "Maj. Gen.", "Brig. Gen.", "Sgt. Maj.", "Lt Cdr", "Staff Sgt."); only three-word RAF titles got entries.
8. Spelling is British ("millimetre", "kilometre"); the voice says the same. The en_GB voice says "lieutenant" as "leftenant".
9. Lowercase `from` is used only for tokens that are no word (checked); everything else is exact-case, so "Gen Z", "Brig" (the
   word brig is lowercase), "Col A" in a spreadsheet and similar stay as they are.
10. Respellings that look like a slur or an obscene spelling are avoided, because the swear filter runs after the bias and a
    user's own list could catch them: the field says MICH "mick" and MCPON "mick-pon" (Navy page), but "mick" is also an ethnic
    slur, so MICH is spelled ("M I C H") and MCPON uses the long form; DFAC is "dee-fak" (as the VA glossary spells it), and FAC
    is spelled ("F A C", as the forward air controller is called today) instead of the Vietnam-era "fack", which also looks
    like an obscene respelling. The 45 words of the default swear list were checked against every `to` word: none matches.

## Findings that affect the engine or the README (all six biases)

These came out of the espeak-ng tests; please confirm them against the espeak-ng build the product ships.

1. **A lone capital A is read as the article "uh"** when letters are spelled with spaces (README examples "A S A P", "A O").
   Confirmed here with espeak-ng; the engine and README now handle it (a standalone A in `to` becomes "eh"), so this file
   writes the plain capital A. It does not reach an A inside a hyphenated word, hence `eh-` in four entries.
2. **"ay-" respellings are read "eye"** (README rule 1 mentions "ay-sap"; the brief gave "ay-wall" and "ay-fees"). `eh-sap` and
   `eh-fees` give the intended sound ("ay-wall" would come out "eye-wall"; the voice already says AWOL right, so the entry
   just repeats it); the README example could say so.
3. **Plural acronyms are broken without an entry**: whole-word matching means "IEDs" never matches "IED", and espeak-ng reads
   "IEDs" as the word "wide", "POWs" as "pow", "UAVs" as "you-av"; for most others (NCOs, MREs, MPs, FOBs, LZs, SEALs) it
   drops the plural s. 23 plurals were added by hand. A code rule would serve every bias: a term whose `from` is capitals or
   digits also matches `from` + "s" or "'s" and says `to` + "s" (after a spelled letter "'s").
4. **Years are only half covered by `military_time`**: a year whose last two digits are 60 to 99 (1776, 1863, 1968, 1975, 1991,
   2060) is not a valid hhmm, reaches the number rule and is read digit by digit ("1975" becomes "one nine seven five").
   Military history text is full of them. Valid ones come out right ("1944" is "nineteen forty four") except 2000 to 2009
   ("twenty hundred", "twenty zero five"). Suggested: in the military bias a standalone four-digit run from 1000 to 2099 that
   is not followed by Z, hrs or h is read as a year (two and two).
5. **The sentence splitter cuts after "Sgt.", "Lt.", "Col.", "Gen.", "Capt.", "Maj.", "Cpl.", "Pvt.", "Spc.", "Pfc.", "Adm.",
   "Cmdr.", "Brig.", "Ft.", "Ret."** (`kTitles` in `src/common/text_split.cpp` has Mr, Mrs, Ms, Dr, St, vs, etc, No, Prof, Sr,
   Jr, Inc, Ltd), so "Sgt. Maj. Smith" is spoken as three pieces. Adding these titles would keep them whole.
6. **Common as the base** (the README now says the engine merges a field's file over `common.json`): a Military user keeps
   Common's e-mail and chat shorthand ("e.g.", "etc.", "btw", "vs." ... espeak-ng alone says "vs." as "V S" and "e.g." as "E G"),
   so this file does not repeat it. Where it does (ASAP, ETA, TBD, TBA, POC, w/, w/o and the other message shorthand the brief
   named) the military reading wins.
7. **A leading dot is read "dot"**: ".50" reaches espeak-ng as ".fifty" and is said "dot fifty". Entries for .50, .45, .308,
   .223 fix it. "5.56" and "7.62" are read "five point five six"; the field says "five five six", "seven six two".
8. **All-caps tokens that contain a vowel are read as words**, which is why so many acronyms fail ("AO" is "ow", "KIA" "kia",
   "COB" "cob", "EOD" "owd", "ETA" the Greek letter "eeta", "DIC" "dick").

## Ambiguous terms and how they were resolved

| Term | Meanings | Resolution |
|---|---|---|
| CO | commanding officer; Colorado; carbon monoxide; company (Iraq SITREP style) | "commanding officer" (README rule 3); "Co." is its own entry, "company" |
| Co. | company; county | "company" |
| MP | military police; Member of Parliament (the default voice is British, defence news says MPs) | **left spelled, "M P"** (explicit entry); MPs gives "M P's"; not "military police" |
| MG | machine gun; major general | "M G" (right for both; "major general" would be wrong for a machine gun) |
| GPMG | general purpose machine gun; British soldiers say "jimpy" | "G P M G" (letters are understood everywhere) |
| SAW, TOW, LAW, SAM | squad automatic weapon etc. | said as words; entries "saw", "tow", "sam" (redundant); LAW has none |
| CAP | combat air patrol (said "cap"); Civil Air Patrol | **no entry**: the voice already says "cap" |
| BCT | brigade combat team; basic combat training | "B C T" (right for both) |
| EOD | explosive ordnance disposal; end of day | "E O D" (right for both) |
| COB | close of business; chief of the boat (submarines) | "C O B" |
| COD | carrier onboard delivery; cash on delivery | "C O D" |
| COP | combat outpost; common operational picture; the word cop | "C O P" |
| OP | observation post; original poster online | "O P" |
| SP | start point; shore patrol; specialist | "S P" |
| USA | United States Army; the country | "U S A" |
| AR | Army Regulation; assault rifle; Arkansas | "A R" |
| CAS | close air support | expanded (service members say both) |
| CSM | US command sergeant major; British company sergeant major | "command sergeant major" (note in the file) |
| WO1, WO2 | US warrant officer one; British warrant officer class one and two | "warrant officer one", "warrant officer two" |
| MSG | master sergeant; message | "master sergeant" |
| SPC | specialist; statistical process control | "specialist" |
| SFC | sergeant first class; surface (weather) | "sergeant first class" |
| CPT | captain; a medical billing code | "captain" |
| LTC | lieutenant colonel; Litecoin | "lieutenant colonel" |
| A1C | airman first class; a blood test | "airman first class" |
| ICW | in coordination with (Al Jazeera glossary); in conjunction with | "in coordination with" |
| NLT | not later than; no later than | "no later than" (how it is said) |
| ACK | acknowledge; TCP acknowledgement | "acknowledge" |
| ROE | rules of engagement; return on equity | "rules of engagement" |
| DIC | dependency and indemnity compensation | "D I C" so it is never read as a rude word |
| Gen., GEN | general | only these two; a bare "Gen" would turn "Gen Z" into "general Z" |
| Ft. | fort; feet | "Ft." and "Ft" become "fort"; the unit `ft` (lowercase, after a number) stays feet |
| km | kilometre; "klick" | **"klick" / "klicks"**; km/h and kph stay "kilometres per hour" |
| nm, NM | nautical miles; nanometres | "nautical mile(s)" (the military meaning; nm in a laser spec is the cost) |
| kt, kts | knots; kilotons | "knot(s)" |
| min | minutes; minimum | "minute(s)" |
| mm | millimetre | "millimetre" for one and many, because in this field it is a calibre ("9mm pistol", "155mm howitzer") |
| bn, BN | billion (defence budgets: "$886bn"); battalion | unit `bn` (after a number) is "billion"; term `BN` is "battalion" |
| WWI, WWII, WW1, WW2 | World War One, Two | expanded (espeak-ng says "W W I" and "double-u double-u two") |
| Z, m, g, s, h, K | single letters | excluded (rule); zulu is a word; Z in "0600Z" is handled by the pattern |

## Excluded terms and why

- **Single letters** (Z, m, g, s, h, K, R, T ...): README rule.
- **Times** (0600, 1430, 0600Z, 0600 hrs): the `military_time` pattern; no term. See finding 4 for years.
- **Pay grades** E-1 to E-9, O-1 to O-10, W-1 to W-5, and **hyphenated aircraft and vehicle designators** (F-16, A-10, B-52, C-130,
  KC-135, AH-64, UH-60, CH-47, MQ-9, T-72, BMP-2 ...): read correctly already ("E five", "F sixteen"). Only F/A-18 (slash) got an entry.
- **NET** ("not earlier than"): requested capitals-only, but it fires in ".NET" (checked in the NVDA change log) and in all-capitals
  headings such as NET INCOME; the military use is rare in prose. Dropped.
- **2d and 3d** (second, third, as in "2d Marine Division"): the case rule cannot tell them from 2D and 3D, which are
  everywhere. The voice says "two D".
- **RE, RA, RAC, TA** (British Army corps): RE is the e-mail "RE:"; the others are rare and collide.
- **HE, AP, DU, WP, FMJ**: ordinary words or already read as letters.
- **Combatant commands** AFRICOM, EUCOM, NORTHCOM, SOUTHCOM, PACOM, STRATCOM, TRANSCOM, CYBERCOM, INDOPACOM, SPACECOM, and
  FEMA, DARPA, DEVGRU, JSOC, MARSOC, AFSOC: espeak-ng already says them as words correctly. (SOCOM, which it gets wrong, is in;
  CENTCOM, NORAD and NATO are in as redundant entries because the brief named them.)
- **Ordinary words**: ROGER, OSCAR MIKE, LIMA CHARLIE, the NATO alphabet words, gunny, top, pax, grunt, NODs (reads as "nods"). Juliett
  and Alfa are read acceptably.
- **Rude or profane acronyms**: SNAFU, FUBAR, TARFU, BOHICA are read by espeak-ng as the clean words ("snafu", "fyoo-bar"), so no
  entry is needed and none was written; FNG, REMF, SSDD, BFE, FIGMO and similar were not added.
- **NATO rank codes** OF-1 to OF-10 and OR-1 to OR-9: seldom said aloud.
- **Universal shorthand** (e.g., etc., btw, fyi, vs.): the Common bias's job (finding 6).
- **Names** (Abrams, Bradley, Stryker, Hellfire, Javelin, Fort Bragg): ordinary words and names.
- **RPA** (read correctly already), **CAP** (the voice says "cap", right for combat air patrol), and MP and MG as "military
  police" / "major general": see the table.

## Units

All 33 keys are case-sensitive abbreviations that stand after a number. Common is merged beneath this file (units by key, the
field's wins): 15 keys repeat Common's reading (cm, ft, hr, hrs, kg, km/h, kph, lb, mi, min, mins, mph, sec, secs, yd); `km` and
`mm` override it on purpose (klick; millimetre for one and many); `psi` is left to Common, which says "P S I" as people do.

| Key | Said | Note |
|---|---|---|
| km | klick, klicks | the field's word; km/h and kph are "kilometre(s) per hour" |
| mi, ft, yd, yds | mile, foot/feet, yard | m (metre) is a single letter and is left out, as in the brief |
| kt, kts | knot, knots | |
| nm, NM, nmi | nautical mile(s) | |
| hr, hrs, min, mins, sec, secs | hour, minute, second | "0600 hrs" becomes "0600 hours" and the pattern then reads it as a time |
| rds, rnd, rnds | round, rounds | `rd` is left out: it matches the end of 3rd, 23rd, 33rd (units run first) |
| lb, lbs, kg | pound, kilogram | |
| mm | millimetre (both numbers) | calibre use; 9mm, 40mm, 155mm |
| cm | centimetre | |
| mph, kph, km/h | mile(s) / kilometre(s) per hour | |
| MHz, kHz, GHz | megahertz ... | radio |
| dB, rpm | decibel(s); "R P M" (spelled, as it is said) | |
| bn | billion | "$886bn" in defence budgets; the term BN is battalion |

## Redundant entries (the voice already says the same; kept for the brief, README rule 2, and to survive a voice change)

ALICE, AWOL, BCT, BDU, BLUF, BX, CAG, CENTCOM, CQB, CVN, DDG, DFAC, DZ, FFG, FOB, GPMG, HLZ, HMG, HOOAH, HOOYAH, HUD, HUMINT,
INTEL, JAG, JTAC, LAV, LHD, LMG, LZ, M16, M1A1, M2, M4, MANPADS, MBT, MEDEVAC, MG, MOUT, MP, MRAP, MRE, MWR, NATO, NCIS, NCO,
NORAD, NVG, OIC, OORAH, OPSEC, PCS, PPE, PT, PX, PZ, QRF, RPG, SAM, SAW, SITREP, SP, SPOTREP, SSBN, SSN, STOL, TBA, TBD, TDY, TOC, TOW,
TRICARE, USA, USAF, VTOL, WARNO, WILCO, medivac (77). Without them the file still has 315 terms.

## Sample sentences (model of the engine; the number rule, which comes later, is not applied; a standalone capital A in a `to` is shown as the engine speaks it, "eh")

- "Sgt. Maj. Smith reported to the CO at 0600Z." becomes "sergeant major Smith reported to the commanding officer at zero six hundred zulu."
- "The MPs and NCOs found two IEDs; the QRF sent a SITREP ASAP, IAW the OPORD." becomes "The M P's and N C O's found two I E D's; the Q R F sent a sit rep eh-sap, in accordance with the op order."
- "The 5.56mm and 7.62 NATO rounds, a .50 cal, 9mm pistols" becomes "The five five six millimetre and seven six two nay-toe rounds, a fifty cal, 9 millimetre pistols".
- "Lt. Col. John Smith (Ret.) served at Ft. Bragg and Andrews AFB." becomes "lieutenant colonel John Smith (retired) served at fort Bragg and Andrews eh F B."
- "Speed 450 kts at 30000 ft, range 50 nm, 1 km, 60 km/h." becomes "Speed 450 knots at 30000 feet, range 50 nautical miles, 1 klick, 60 kilometres per hour."
- "Meet at 1430 hrs; DD-214, BAH, R&R then PCS." becomes "Meet at fourteen thirty hours; D D two fourteen, B eh H, R and R then P C S."

## For the reviewer

1. Listen to the unsourced word readings (list under Sources), the four `eh-` respellings and "klick".
2. Decisions that depart from the brief's wording: MP and MG stay spelled; NET dropped; CAP and the GPMG "jimpy" reading not
   used; "ay-" respellings replaced by `eh-`; ".50 cal" is covered by the term ".50".
3. Findings 3 (plurals), 4 (years) and 5 (sentence splitter) still need an engine decision and change the reading of ordinary
   military text the most; findings 1, 2 and 6 are already covered by the README.
4. If 392 is more than wanted, the 77 redundant entries can go without loss.
5. Overlap with `common.json` as it stands (Common is merged beneath): the same `from` in ETA, w/ and w/o (same sound);
   EOD, POV, TBD and NATO exist there in lowercase (any casing), and this file's capital forms are matched first; Capt., Lt.
   and Sgt. exist there capitalised and here any-case (same result). Units `km` (klick) and `mm` (one form) override Common on purpose.
