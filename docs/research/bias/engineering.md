# Engineering bias: research notes

File: `data/bias/engineering.json` (`"name": "engineering"`, `"title": "Engineering"`, `"version": 1`, `"patterns": []`).
Field: mechanical, electrical and electronic, civil and structural, chemical and process, manufacturing, CAD/CAM,
materials, standards, units and measurements. Researcher notes for the reviewer; nothing here ships.

## Counts

| Item | Count |
| --- | --- |
| terms | 330 (111 all-lowercase `from`, which match any casing; 219 exact-case) |
| units | 60 (the README cap) |
| terms carrying a `note` | 152 |
| terms that use the letter-A respelling "eh" (see "How the voice reads acronyms") | 64 |
| explicit plural terms | 17 |
| terms whose reading differs from the espeak-ng default, en-us | 267 of 330: 163 in both modes, 87 only as a one-word utterance, 17 only inside a sentence |
| terms that repeat the default in both modes (kept because the brief named them, for the mixed-case plural, or for stability) | 63 |

The last two rows come from the phoneme audit described next. The en-gb-x-rp numbers are within a few entries of these.

## Method

1. Read `data/bias/README.md`; followed its format, case rule and exclusions.
2. Harvested acronym and shorthand lists from the sources below (more than 1,100 distinct tokens), plus units from
   NIST and Wikipedia.
3. Phoneme audit. For every candidate I ran the written form and the proposed `to` through the espeak-ng that ships
   inside the Python package `piper-tts` 1.4.2 installed on this machine (`piper.phonemize_espeak.EspeakPhonemizer`,
   voices `en-us` and `en-gb-x-rp`) and compared the IPA with a letter-by-letter reading. This is the same
   phonemizer family the Piper voices use, so it shows what the voice would say before any replacement. I did not
   listen to audio and did not run the SAPI engine; IPA only.
4. Kept the entries whose default reading is wrong, plus everything the brief named; dropped the rest to stay under
   350 terms; added the wrong-default tokens found in step 3; re-tested every dropped token inside a sentence.
5. Simulated the README's engine on ten engineering sentences (units first, then terms, longest `from` first) and
   phonemized the result. All read as intended (examples at the end).

## Sources

Acronym and shorthand lists (all opened):

- https://en.wikipedia.org/wiki/Engineering_drawing_abbreviations_and_symbols
- https://rfcafe.com/references/electrical/tech-abbreviations.htm
- https://www.designreview.byu.edu/collections/useful-acronyms-and-abbreviations-in-product-development (marks the
  acronyms said as words: CAD, CAM, BOM, GUI, ISO, ANSI, NIST, OSHA)
- https://www.archtoolbox.com/civil-engineering-abbreviations/
- https://archtoolbox.com/structural-abbreviations
- https://www.archtoolbox.com/electrical-abbreviations/
- https://engineeringtoolbox.com/piping-hvac-abbreviations-d_1694.html
- https://www.rtautomation.com/industrial-library/industrial-automation-acronyms/
- https://red-seal.ca/eng/trades/weld/app-a.shtml
- https://www.red-seal.ca/eng/trades/industrialmech/app-a.shtml
- https://www.red-seal.ca/eng/trades/refrig-ac-mech/app-a.shtml
- https://automationforum.co/pid-common-abbreviation/
- https://engineersuniverse.com/studios/civil-site/engineering-abbreviations-acronyms
- https://constructionmanual.deldot.gov/index.php/Part_H_-_Glossary_%26_Acronyms (Delaware DOT; lists PE as
  polyethylene and AC as asphalt cement)
- https://en.wikipedia.org/wiki/SCADA and https://en.wikipedia.org/wiki/Heating,_ventilation,_and_air_conditioning
  (acronym lists)

Pronunciation evidence (opened):

- https://www.dictionary.com/browse/mosfet (mos-fet), /hvac (aych-vee-ay-see, aych-vak), /osha (oh-shuh, osh-uh),
  /ansi (an-see), /triac (trahy-ak), /lidar (lahy-dahr), /cmos (see-maws, see-mos), /oled (oh-el-ee-dee, oh-led),
  /cad (kad), /iso (lists the word "iso" as ahy-soh; the organization entry has a British IPA only)
- https://en.wiktionary.org/wiki/CMOS (UK /ˈsiːmɒs/), /ANSI (US /ˈænsiː/), /HVAC (/ˈeɪt͡ʃˌvæk/ and
  /ˌeɪt͡ʃ.vi.eɪˈsi/), /UART (/ˈjuːɑː(ɹ)t/); no pronunciation on /MOSFET, /SCADA, /NEMA, /ASME
- https://en.wikipedia.org/wiki/Institute_of_Electrical_and_Electronics_Engineers ("eye-triple-ee"),
  https://en.wikipedia.org/wiki/ASHRAE (/ˈæʃreɪ/),
  https://en.wikipedia.org/wiki/Occupational_Safety_and_Health_Administration (/ˈoʊʃə/)
- Web search only, not opened: a Youdao dictionary entry gives [ˈniːmə] for NEMA; pronounce.tv (low reliability)
  gives "az-mee" for ASME. No reliable source was found for AASHTO, SCADA, NEMA, ASME, FMEA or RoHS, so those
  readings are field usage and are flagged in the `note`s.

Units and style:

- https://www.nist.gov/pml/special-publication-811/nist-guide-si-chapter-9-rules-and-style-conventions-spelling-unit-names
  (unit names are ordinary nouns; lux, hertz, siemens do not change in the plural; "per" and "squared" are spelled out)
- https://www.nist.gov/pml/owm/writing-si-metric-system-units (a unit name is plural only when the number before it
  is more than one: "0.25 liter", "250 milliliters"; symbols are never pluralized)
- https://physics.nist.gov/cuu/Units/checklist.html (symbols are unaltered in the plural)
- https://www.electronics-notes.com/articles/basic_concepts/si-system-international/si-units-symbols.php
- https://en.wikipedia.org/wiki/Ohm (the Ohm sign U+2126 is canonically equivalent to Greek capital omega U+03A9,
  the preferred character; "kilohm" and "megohm" are the usual short forms)
- https://en.wikipedia.org/wiki/Mu_(letter) (micro sign U+00B5 and Greek small mu U+03BC are different characters)
- https://en.wikipedia.org/wiki/Pound_per_square_inch (psi, psig, psia, ksi), https://en.wikipedia.org/wiki/Kip_(unit),
  https://en.wikipedia.org/wiki/Horsepower, https://en.wikipedia.org/wiki/Pound-foot_(torque) (lb-ft, ft-lb, in-lb),
  https://en.wikipedia.org/wiki/Newton-metre (N.m, Nm)

Tried but unusable: misumi-ec.com electrical list (HTTP 403), wtcs.pressbooks.pub blueprint glossary (403),
flexpowermodules.com (404), r.datuan.dev AskEngineers acronym wiki (403), nema.org popular acronyms (404),
safetyandhealthmagazine.com OSHA pronunciation column (404), two agency PDFs that came back as compressed binary
(FDOT abbreviations, Red Seal construction electrician acronyms), en.wiktionary.org/wiki/AASHTO (no entry).

## How the voice reads acronyms (findings that affect the engine and the other bias files)

These come from the phoneme audit and apply to every bias file, not only this one.

### Finding 1: a word alone is read differently from a word in a sentence

espeak-ng (the phonemizer behind Piper) treats a one-word utterance, which is what a screen reader sends when the
user moves word by word, differently from the same word inside a sentence:

| Token | Alone (en-us) | Inside "the X unit" |
| --- | --- | --- |
| `PSI` | "sigh" | P S I |
| `psi` | "sigh" | "sigh" (lowercase stays a word in both) |
| `LED` | the word "led" | L E D |
| `IC`, `ABS`, `UPS`, `GIS`, `MCU`, `ADC` | "ike", "abz", "ups", "jiss", "muh-koo", "adk" | spelled |
| `CAD`, `BOM`, `ISO` | "cad", "bom", "eye-zoh" | C A D, B O M, I S O (the field says "cad", "bom", "eye-so") |
| `MIG`, `TIG`, `PEX`, `MUX`, `DIP`, `PIC`, `MIL-SPEC` | words | spelled letter by letter |
| `mcu`, `adc`, `esd`, `spi`, `pid`, `emf` (lowercase) | words ("muh-koo", "adk", "ezd", "spy", "pid", "emf") | the same words |
| `OSHA`, `NEMA`, `ANSI`, `SCADA`, `MOSFET`, `CMOS`, `ASME` | words | the same words (but NEMA is "nem-uh", ASME "uh-smeh", SCADA "skah-duh", CMOS "see-mahs", MOSFET "mahs-fit") |

So an entry can fix the one-word case, the in-sentence case, or both. Of the 330 entries, 163 fix both, 87 fix only the
one-word case, 17 fix only the in-sentence case (CAD, CAM, BOM, BIM, DIN, DIP, PET, PEX, MIG, TIG, MUX, PIC, VAR, HAZ,
MIL-SPEC, dac, fet), and 63 repeat the default. A research list built from one test alone would be wrong; I tested
both.

### Finding 2: a bare capital "A" in a spelled run is read as the article

espeak-ng (en-us and en-gb-x-rp) reads the letter A as the weak article /ɐ/ ("uh") whenever text follows it, even at the
end of the replacement. The README's own example "A S A P" comes out "uh ess uh pee":

| Text sent to the phonemizer (en-us) | IPA |
| --- | --- |
| `A S A P` | ɐ ˈɛs ɐ pˈiː |
| `A C` | ɐ sˈiː |
| `eh S eh P` | ˈeɪ ˈɛs ˈeɪ pˈiː |
| `eh C` | ˈeɪ sˈiː |
| `P C B A assembly` | pˈiː sˈiː bˈiːʲ ɐ ɐsˈɛmbli |
| `P C B eh assembly` | pˈiː sˈiː bˈiːʲ ˈeɪ ɐsˈɛmbli |
| `ay C` | ˈaɪ sˈiː (wrong: "ay" is read "eye") |
| `A-S-A-P` | ˈeɪˈɛsɐpˈiː (hyphens do not fix the middle A) |

"eh" is read /eɪ/ in both accents ("eigh" does the same). I used "eh" for every standalone A, so entries such as ACI,
ABS, ASTM, ADA, GMAW, PPAP, QA read "eh C I", "eh B S" ... in the JSON. Capital I, O and every other letter are fine.
If the engine later converts a lone "A" itself, the "eh" entries stay harmless. The reviewer should check the other bias
files for the same problem: anything with an A in a spelled run (ASAP, ATM, FAQ, ETA, RSVP, AKA, BTW) is read wrongly
as the README describes it.

### Finding 3: plurals

The whole-word rule means `from: "LED"` never matches "LEDs". Alone, the default loses the s or worse (en-us IPA):
`LEDs` -> lˈɛd (the word "led"), `ICs` -> ˈaɪk, `PCBs` -> P C B (no s), `MCUs` -> məkˈuː, `ADCs` -> ˈædk, `FETs` -> fˈɛt,
`DACs` -> dˈæk, `BOMs` -> bˈɑːm. Inside a sentence most plurals keep the s (`PCBs`, `LEDs`, `ICs`, `PLCs`, `MCUs`, `DACs`), though the voice spells
`FETs` and `DACs` where the field says "fets" and "dacks", and `OEMs`, `ASICs` and `FPGAs` still lose the s. I added 17 explicit plurals: leds, ICs, pcbs, plcs, mcus,
adcs, dacs, fets, mosfets, oems, fpgas, vfds, rtds, lcds, bjts, asics, BOMs. The plural syllable is written as a word so
the voice says it: "L E dees", "P C bees", "I sees", "M C ewes", "F P G ehs". Better fix for the engine author: treat a
trailing lowercase s (or 's) after an all-caps `from` as a plural and append the plural sound, instead of one entry per
acronym.

### Finding 4: unit matching needs more than letters

- Unit keys here contain "/", "-", superscripts and non-ASCII characters: `L/min`, `m/s`, `km/h`, `m³/h`, `lb-ft`,
  `ft-lb`, `mm²`, `m²`, `m³`, `cm³`, `°C`, `°F`, `Ω`, `kΩ`, `MΩ`, `µF`. The engine must match them as plain strings,
  longest key first, with a boundary check after the key (so `m` or `s` never matches inside `mm` or `ms`), in both
  attached ("5mm") and spaced ("5 mm") forms.
- `µ` has two code points in real text: U+00B5 (micro sign) and U+03BC (Greek mu). The README says keys are matched
  exactly, so I included both for the four most used (`µF µH µm µs` and `μF μH μm μs`). If the engine folds characters
  (NFKC), drop one set. The Ohm sign U+2126 is canonically equivalent to U+03A9, so any NFC pass already covers it; I
  used U+03A9 only.
- Singular or plural: the README does not say which the engine picks. NIST says the unit name is plural only when the
  number is more than one ("0.25 liter"); everyday speech says "zero point five kilograms". Either is defensible.
- The cap of 60 forced choices. Units written after a space are also carried as terms where a plural-neutral reading
  works (rpm, ppm, psi, psig, psia, kpsi, ksi, cfm, gpm, btu, mph, MWh, kJ, kcal, in-lb, in-lbs, ft-lbs, kohm, uA, uV,
  kva); those match "100 psi" but not "100psi", so only psi has both forms.
- Single-letter units (V, A, W, N, K, m, g) are excluded as the brief says. Default readings (en-us): "5 V" five vee,
  "5 A" five ay, "3 W" three double-u, "10 N" ten en, "5 m" five em, "5 g" five gee. That is understandable but not the
  unit words. If a slot is ever freed, V and A directly attached to a number (5V, 3.3V, 2A) are the safest single
  letters to add; W, N and K collide with directions ("5 W", "I-5 N") and "5 K run".

## Reading conventions used

- Spell it when the field spells it: "P C B", "L E D", "F P G eh". Letters are separated by single spaces; the letter
  A is written "eh" (Finding 2).
- Say it as a word when the field does, written the way the voice should say it: "cad", "cam", "bom", "bim", "moss-fet",
  "moss", "see-moss", "skay-duh", "oh-shuh", "az-mee", "nee-muh", "ash-toe", "ash-ray", "smack-nuh", "dack", "fet", "mig",
  "tig", "pecks", "pick", "mucks", "var", "haz", "gan", "cress", "din", "dip".
- Expand when the field says the long form or when the shorthand is drawing notation: "drawing", "typical", "maximum",
  "unless noted otherwise", "stainless steel", "normally open", "factor of safety".
- Hyphens only between syllables of a word-reading; no digits in `to` (numbers are words: "R S two thirty two").
- Lowercase `from` is used for non-words that appear in any casing in chat, code and datasheets (adc, mcu, pcb, psi,
  rpm ...); exact-case `from` is used when the lowercase form is a word or a name (LED, UPS, VAC, REV, MAX, EMI, ECO,
  PET, UNO) or when the casing carries meaning (Cu, Ra, GaN, SiC, PoE, kJ, MWh, Vin).
- Unit words use British spelling like the README's example ("millimetre", "litre"). The voice says "metre" and
  "meter" identically; I phonemized every unit word in en-us and en-gb-x-rp and all read normally. "micron" is used for
  the micrometre because that is what is said on the shop floor. "kilohm" and "megohm" follow Wikipedia/NIST usage.
  "henries" is the NIST plural. "kiloamp" and "milliamp" are the spoken forms. Spelled units such as "P S I" stay
  letters because that is how psi is said.
- Elements: only unambiguous symbols that engineers read as the element: Cu copper, Fe iron, Zn zinc, Pb lead
  (written "led" so the voice does not say "leed"), Sn tin, Ni nickel, Ti titanium. Formulas of process chemicals are
  spelled letter by letter (NaOH, KOH, NaCl, CaCO3, H2SO4, SO2, NO2, CO, TiO2, Fe2O3, CO2, H2S).

## Ambiguous terms and how they were resolved

| Term | Readings in the field | Chosen | Why |
| --- | --- | --- | --- |
| AC, DC, A/C, AC/DC, DC/DC | "A C" or "alternating current"; AC is also air conditioning (HVAC), asphalt cement (civil, DelDOT list), across corners (drawings) | "A C", "D C", "A C D C" | The field spells them (rule 1), and a spelled form is right in every sense, including an HVAC "AC unit" that "alternating current unit" would get wrong. The README's rule-3 example says alternating current for AC; to follow it literally change the `ac`, `ac/dc` and `A/C` entries. |
| PE | polyethylene, professional engineer (BYU, engineersuniverse), protective earth, potential energy; medical: pulmonary embolism | "P E" | No sense is decidable from the letters; "P E" is what is said for all of them and also matches the medical file. The brief suggested "polyethylene". |
| ID, OD | identification / inside diameter; outside diameter / overdose | "I D", "O D" | Engineers say the letters. Alone, OD is read "odd". |
| PO | purchase order, post office (PO Box), polonium | "P O" | People say the letters; the default is "poh". The brief suggested "purchase order". |
| BOM | "bom" (BYU: said as a word), "B O M", "bill of materials" | "bom" | Rule 1: the field says it as a word. The long form is a one-word change. |
| HP | horsepower, Hewlett-Packard, high pressure, high point | no term, no unit key | The default "H P" is what people say. A unit key "hp" would be the right tool (only after a number) but did not fit the 60-key cap. |
| SS | stainless steel, sanitary sewer, steady state, steamship | "stainless steel" | The brief; the `note` records the clashes. |
| MIN, MAX, REV, REF, NOM, TOL, STD | drawing words; MIN can be minutes | expansions, capitals only | On drawings MIN is minimum; lowercase min, max, rev, ref are ordinary words. |
| ISO | "eye-so" or "I S O" | "eye-so" | Dictionary.com and BYU. The default says "eye-zoh" alone and "I S O" in a sentence. |
| ASME | "az-mee" or "A S M E" | "az-mee" | The brief; shorter at screen-reader speed; no dictionary entry. |
| FMEA | "F M E A" or "fuh-mee-uh" | letters | Most common; the default alone says "eff-mee". |
| RoHS | letters, "rose", "row-hoss" | letters | Unambiguous and understood; the brief left it open. |
| SCADA | "skay-duh" (field) vs the default "skah-duh" | "skay-duh" | Field usage; neither is in a dictionary. |
| DAC | "dack" or letters | "dack" | Audio and electronics say "dack"; alone the default already does, in a sentence it spells it. |
| SPI, I2C | letters or "spy", "I two C" | "S P I", "I squared C" | The default says "spy" for SPI. |
| VIN | volts in vs vehicle identification number | "V in" | The electrical sense is far more frequent here; the `note` records the clash. Vin and Vout (mixed case) have no clash. |
| UPS, LED, VAC, ECO, FAT, SAT | words in lowercase (ups, led, vac, eco, fat, sat) | exact capitals only | Case rule. |
| EMI | given name "Emi" | exact capitals only | Alone, the default reads "emmy". |
| DI, CI, OC, PA, CO | cast/ductile iron, deionized; open collector, on center; power amplifier, public address; carbon monoxide | letters | The letters cover every sense; alone the defaults are "dye", "sigh", "ock", "pah", "koh". |
| PSI / psi | pounds per square inch; Greek letter psi | "P S I" for any casing | Lowercase psi is "sigh" even inside a sentence, which is badly wrong in this field. The Greek-letter reading is lost, which is acceptable here. |
| DIP, PIC | dual in-line package / ductile iron pipe; Microchip PIC / picture | "dip", "pick" | The field says them as words; in a sentence the voice spells them. |
| Ra, Rz | surface roughness; Egyptian god, radium | "R A" for Ra | Rz needs nothing. |
| Pb | lead (metal) | "led" | A spelled "lead" would be read "leed". |
| SiC, GaN | "sick", "gan" | "silicon carbide", "gan" | The long form avoids the "sick" clash. |
| dia | diameter; a given name | lowercase `from` (any casing) | Covers DIA and "dia." on drawings; the name risk is accepted. |
| sch | schedule (pipe) vs school | "schedule" | The default is "sh". "Sch." for school is rare in this field. |
| N/C, N/O | normally closed/open | expansions | NO and NC alone are too ambiguous, so only the slash forms. |

## Terms deliberately excluded

- Ordinary words in that casing: STEP (CAD format), REACH, SEER, FIN, DIM, RAD, THRU, SAW, SPEC, MACH, HIP, kip.
- Single letters: V, A, W, N, K, m, g, and every other single-letter symbol; `in` (unit) is a word.
- Time markers: AM, PM (preventive maintenance, additive manufacturing) would break "5 PM".
- BS (British Standard): profanity-adjacent; the voice spells it correctly anyway.
- Element symbols that are names, words or other things: Al, Mo, Au, Ag, Cr (crore), Mn (million), Mg ("5 Mg" for
  milligram), Si, Co, Ge, He, In, As.
- PT, RT, UT, MT, VT, CT, TC, SIL, SIS, MOC, TOC, COD, BOD: read as letters by default or too ambiguous (thermocouple
  vs temperature coefficient; penetrant test vs pressure transmitter).
- Words and acronyms the voice already says as the field does in both modes, so an entry would only repeat it: laser,
  radar, sonar, fifo, gui, ram, rom, nasa, spice, op-amp, usb, hdmi, darpa, hazop, peek, leed, nist, uart, oled, triac,
  diac, lidar, jtag, jedec, kvar, nox, sox, can, lipo, plus most spelled acronyms with no vowel (SPDT, DPDT, NPN, PNP,
  UV, VHF, RMC, RNC, MCP, VRF, SPC, WPS, NDT, CMM, HRC, KPI, MRP, PLM, PFD, PPE, SDS, MSDS, NCR, CSA, LDPE, XLPE, CPVC,
  PTFE, FRP, GRP, scr, ldo, ntc, ptc, pfc, smps, ttl, vdd, vss, vsd, gfci, rtu, ksf, klf). Several were in earlier
  drafts and were removed to make room for entries whose default is wrong.
- Medical senses (ECG/EKG, PET scan, MRI): the medical file.
- Units left out for the 60-key cap: yd, mi, MN, bar, mbar, N.m (middle dot form), hp, HP, dB, dBm, Wh, Ah, MJ, mol, ppb,
  lpm, ksi, kJ, kcal, MWh, mph, rpm, cfm, gpm, BTU, ppm, kVA, mil. The spaced forms of ksi, kJ, kcal, MWh, mph, rpm,
  cfm, gpm, BTU, ppm, kVA are terms; the rest keep the voice's default ("dB" reads "dee bee", "hp" reads "aitch pee",
  "bar" is already a word). Units whose default is already acceptable were prioritized last: dB, hp, bar, mph.

## Units kept (60)

Length, area and volume: mm, cm, km, ft, nm, µm, μm (micron), mm², m², m³, cm³, m³/h. Mass: kg, lb, lbs, oz.
Force and torque: kN, kNm, Nm, lb-ft, ft-lb. Pressure: Pa, kPa, MPa, GPa, psi. Electrical: kV, mV, kA, mA, kW, MW,
mW, kWh, mAh, Hz, kHz, MHz, GHz, Ω, kΩ, MΩ, µF, μF, nF, pF, mH, µH, μH, uF, uH. Time: ms, µs, μs, ns. Temperature: °C,
°F. Flow and speed: L/min, m/s, km/h. Without these the default says "twenty em em", "fifty aitch zee", "ten kay
omega", "four point seven you eff", "five thousand em ah", "two point five em em two".

## Things for the reviewer to look at

1. Finding 2 (the "eh" respelling). It changes how every spelled run with an A should be written, in all bias files.
2. Finding 1 (alone versus in a sentence): whether the engine should treat a one-word utterance specially.
3. AC/DC spelled versus the README's "alternating current" example; PE spelled versus polyethylene; PO and ID/OD
   spelled; BOM as "bom"; HP left to the default.
4. Word readings with no dictionary source: AASHTO "ash-toe", NEMA "nee-muh", ASME "az-mee", SCADA "skay-duh", RoHS
   letters, FMEA letters. Worth an audition by ear.
5. The 17 explicit plurals (Finding 3) and the decision to cover both micro-sign code points (Finding 4).

## Sample simulation (engine rules from the README, then espeak-ng en-us)

Input: `Replace the LEDs on the PCB, then check the BOM and the PO.`
After replacement: `Replace the L E dees on the P C B, then check the bom and the P O.`

Input: `AC motor, 5 HP, 460 VAC, NEMA 4X enclosure per UL 508A.`
After replacement: `eh C motor, 5 HP, 460 V eh C, nee-muh 4X enclosure per U L 508A.`

Input: `OD 25 mm, ID 20 mm, cable 2.5 mm², flow 12 m³/h at 45°C.`
After replacement: `O D 25 millimetres, I D 20 millimetres, cable 2.5 square millimetres, flow 12 cubic metres per hour at 45 degrees Celsius.`

Input: `ISO 9001 and ASME B31.3 apply; use SS 316L, Sch 40 pipe at 100 psi.`
After replacement: `eye-so 9001 and az-mee B31.3 apply; use stainless steel 316L, schedule 40 pipe at 100 P S I.`
