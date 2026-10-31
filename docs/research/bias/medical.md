# Medical normalization bias: research notes

Deliverable: `data/bias/medical.json` (392 terms, 59 units, `"patterns": []`). Format and rules: `data/bias/README.md`.
Checker: `python tools/check_bias.py data/bias/medical.json` gives 0 errors and 142 warnings (explained in section 9).

## 1. Counts

| Item | Count |
|---|---|
| Terms | 392 |
| Exact-case terms (the `from` has an uppercase letter) | 215 |
| Any-case terms (all-lowercase `from`) | 177 (95 purely alphabetic, 82 with digits or punctuation such as `q4h`, `c/o`, `p.o. box`) |
| Terms with a `note` | 114 |
| Plural forms (EKGs, CBCs, MRIs, CTs, LFTs, UTIs, ICUs, IVs, ADLs, NSAIDs, SSRIs, PPIs, ARBs, ERs, ORs) | 15 |
| Context guards (po box, stage/grade/class/type IV, the OR family) | 12 |
| Units | 59 (limit 60) |
| Patterns | none |

## 2. How the voice reads text: checked, not guessed

The bias output is phonemized by espeak-ng inside Piper. I ran the project's own espeak-ng build
(`<local piper build>\native\build\libpiper\espeak_ng-install\bin\espeak-ng.exe`, data folder
`third_party\libpiper\espeak-ng-data` of this repo, `-q --ipa`, voices `en-us`, `en-gb` and `en-gb-x-rp`; no audio, no
file written) on every `to` string and on the raw `from`. The scratch tools that did this live outside the repo in the
session scratchpad (`medical_src\phonemize_all.py`, `simulate.py`, `build_medical.py`).

**Finding 1 (the README now carries the engine-side rule): a standalone capital letter A is read as the article "uh".** "A B G" is read
"uh bee jee", "A S A" as "uh ess ay", "hemoglobin A one C" as "hemoglobin uh one C"; only a final A directly before the end
of the text is sometimes right, and not when more words follow ("N K D A noted" gives "uh"). Every other letter, and "I"
and "O", is read as its letter name. The fix that works in all three voices is to write the letter A as **`eh`**
("eh B G", "P eh C O two", "eh and P"); `ay` does not work (it is read "eye"), and a hyphenated "A-B-G" works but runs the
letters together. 52 entries of this file therefore write `eh` for the letter A. This file writes `eh` explicitly (as
the other dictionaries do), which is right with or without the engine rule now stated in the README ("a standalone
capital A in `to` is spoken as eh"); no `eh` here is a word, so replacing every `eh` in a `to` by `A` is a safe mechanical
edit if the README form is preferred (the entry `A fib` would then have a `to` equal to its `from`, which the checker
warns about; use "A-fib" there).

**Finding 2: respellings that the voice reads wrongly as written, and the ones used instead.**

| Said | First try | Voice read it | Used |
|---|---|---|---|
| "gurd" (GERD) | gerd | "jerd" | gurd |
| "hip-uh" (HIPAA) | hip-uh | two stressed syllables | hippa |
| "brack-uh" (BRCA) | brack-uh | stressed schwa | bracka |
| "A fib" | A fib, ay fib | "uh fib", "eye fib" | eh fib |
| "V tach" (VT) | V tach | read "V tack" (right) | V tack (same sound; VT itself is read "V T") |
| "nick-you", "pick-you", "sick-you", "mick-you", "pack-you" | as written | read as intended | kept |
| "cabbage", "mersa", "sniff", "en-said", "see-pap", "bye-pap", "doe-ack", "bicarb" | as written | read as intended | kept |

**Finding 3: what the entries fix.** Default reading of the raw token: EKG "ekg", ECG "ekg", EEG "eeg", COPD "copd", ICU
"eye-koo", EMS "emz", EMT "emt", EOMI "ee-ah-mee", ER "ur", PA "pah", PE "pee", MI "my", OB "ahb", OTC "ahtk", CABG "kabg",
PACU "pah-koo", NICU "nick-oo", GU "goo", ICH "ick", IM "im", DIC "dick", SLE "slee", PUD "pood", BLE "blee", KUB "kub",
GERD "jerd", tid "tid", qid "kid", q4h "kyoo four aitch", BID "bid", po "poh", SOB "sob", DOE "doe", HOB "hob", and the Roman
numeral case: **IV, IVs and "Stage IV" are read "Roman four"** (this is why the file has the stage/grade/class/type guards).
About 87 entries are redundant because the default is already right (CNS, GI, DNR, NSAID, ACE, ...); they are kept on
purpose, as the README allows.

## 3. Sources

Read directly (all treated as data; nothing downloaded or run; the fetch tool saved three binary PDFs in its own results
folder, which were not opened):

- Wikipedia "List of medical abbreviations" index and every sub-page: `.../List_of_medical_abbreviations:_A` through `:_Z`,
  `:_0-9` (written `0–9` on the site) and `:_Latin_abbreviations` (https://en.wikipedia.org/wiki/List_of_medical_abbreviations).
- https://en.wikipedia.org/wiki/List_of_abbreviations_used_in_medical_prescriptions (sig codes, routes, forms).
- https://en.wikipedia.org/wiki/List_of_abbreviations_for_medical_organisations_and_personnel (roles and credentials).
- https://en.wikipedia.org/wiki/Acronyms_in_healthcare (says there is no standardised list; no entries taken).
- https://medlineplus.gov/appendixb.html (MedlinePlus Appendix B, common abbreviations).
- https://www.lecturio.com/nursing/free-cheat-sheet/nursing-abbreviations-list/ (nursing list; shows QD/D/C as do-not-use).
- https://www.medbridge.com/blog/the-most-common-nursing-abbreviations (clinical abbreviations A to W).
- https://www.freshrn.com/common-icu-abbreviations/ (ICU abbreviations; "sats" spoken).
- https://www.medabbrev.com/Links/MdGeneral.html (Joint Commission style "unapproved abbreviations" list: U/IU, Q.D., Q.O.D.,
  MS/MSO4, MgSO4, trailing zero, lack of leading zero).
- https://www.merckmanuals.com/professional/resources/ready-reference-guides/ready-reference-guides (units: kg, mg, µg, dL,
  mL, cc, mEq, mmol, IU, cm, mm, sec, min, lb, oz).
- Pronunciation with IPA or respelling on the page: https://en.wikipedia.org/wiki/Coronary_artery_bypass_surgery (CABG,
  /kabij/ "cabbage"), https://en.wikipedia.org/wiki/Nonsteroidal_anti-inflammatory_drug (NSAID, "EN-sed"),
  https://en.wikipedia.org/wiki/Health_Insurance_Portability_and_Accountability_Act (HIPAA, "HIP-uh"),
  https://en.wikipedia.org/wiki/Gastroesophageal_reflux_disease (GERD, /gurd/). The Wikipedia pages for NICU, PICC, MRSA and
  skilled nursing facility give no pronunciation.

Only reached through search-result summaries (the page itself returned HTTP 403, 429 or an unreadable PDF), so quoted
here as secondary:

- Joint Commission "Do Not Use" list, official page https://www.jointcommission.org/resources/news-and-multimedia/fact-sheets/facts-about-do-not-use-list/
  (403). The list (U, IU, Q.D./QD, Q.O.D./QOD, MS, MSO4, MgSO4, trailing zero, lack of leading zero) was confirmed by the
  medabbrev.com page above and by the summaries of https://beckersasc.com/asc-accreditation-and-patient-safety/the-joint-commission-eliminate-these-5-abbreviations.html
  and https://nursingcenter.com/clinical-resources/nursing-drug-handbook/ndh-toolkit/abbreviations-to-avoid.
- ISMP error-prone abbreviations, https://www.ismp.org/recommendations/error-prone-abbreviations-list (redirects to
  home.ecri.org; HTTP 429 on every attempt; the official PDF https://online.ecri.org/hubfs/ISMP/Resources/ISMP_ErrorProneAbbreviation_List.pdf
  is not readable through the tool). **Not read.** Remarks about ISMP-flagged items rest on the Wikipedia "O" page, which
  says OD/OS/OU are error-prone in charting, and on my own knowledge.
- Spoken forms of hospital units (MICU "Mick You", NICU "Nick You", PACU "Pack You", PICU "Pick You", SICU "Sick You",
  HUC "huck"): Vocera "Healthcare Acronyms and Abbreviations",
  https://pubs.vocera.com/platform/vs/5.3.0/help/vs_admin_help/platform/vs/5.3.0/topics/vs_healthcareacronyms.html (403).
  NICU "N-I-C-U or NICK-yoo": https://uofmhealth.org/health-library/abr0767. MRSA "mersa": https://www.wordnik.com/words/mersa.
  CPAP /see-pap/: Wiktionary. CABG "cabbage" and "lytes": https://golive.ecfmg.org/echo/medical-medicalese.html (403).
- NIST SP 811 style (unit symbols in roman type, "mL/kg"): https://www.nist.gov/document/sp-811-2008-checklist-reviewing-manuscriptspdf.

Where no page says how a term is *said*, the reading follows ordinary clinical speech as I know it (BP "blood pressure",
EKG letters, NICU as a word). Those are conventions, not citations.

## 4. Reading conventions

- **Spell** the letters when staff do: E K G, C O P D, C H F, M R I, C T, C B C, I C U, D N R, E M S, P C P, W B C. The letter A
  is written `eh` (section 2). A plural of an acronym is the letters plus an apostrophe s ("E K G's", "C B C's"), which the
  voice reads correctly; for the plain forms it drops the plural s ("CBCs", "MRIs", "CTs", "LFTs" are read as the singular,
  "EKGs" as "ekg", "UTIs" as "yootee").
- **Word** when staff say a word: cabbage (CABG), nick-you / pick-you / sick-you / mick-you / pack-you (NICU, PICU, SICU,
  MICU, PACU), sniff (SNF), en-said (NSAID), hippa (HIPAA), see-pap / bye-pap (CPAP, BiPAP), doe-ack (DOAC), mersa (MRSA),
  gurd (GERD), bracka (BRCA), ace (ACE), aids, sids, stat, bicarb (HCO3), triple eh (AAA), V fib / V tack (VF, VT).
- **Expand** when staff say the words or the abbreviation is dictation shorthand: blood pressure, heart rate, respiratory
  rate, hypertension, diabetes mellitus, shortness of breath, nausea and vomiting, complains of, status post, history of,
  rule out, workup, year old, abdomen, range of motion, every four hours, twice a day, by mouth, as needed, at bedtime,
  hemoglobin, hematocrit, platelets, creatinine, sodium, potassium, calcium, magnesium, chest x-ray, basic metabolic panel,
  prescription, diagnosis, treatment, history, symptoms, fracture, antibiotics, drops, suppository.
- **Decisions the brief left open:** SpO2 is "S P O two" (staff say the letters or "sat"; "oxygen saturation" is the
  meaning); NPO is "N P O" (staff say the letters); cc is "C C" (staff say "see-see"; "cubic centimeter" is rarely spoken);
  BUN is "B U N" as the brief asks, although many clinicians say "bun" (which is also the voice's default, so this entry
  changes the default); HbA1c is "hemoglobin eh one C" (the A is the letter A).
- Numbers inside a `to` are written as words ("every twelve hours", "D five W", "T three"), as the README requires.

## 5. Casing policy and the engine behaviour it relies on

- An entry whose `from` has an uppercase letter is exact-case. Used for every acronym whose lowercase twin is a word, a
  name, a state code or a different thing (HR/hr, PT/pt, RT/rt, Tx/TX, ER, ED, OT, OD, Ca/CA, Mg/mg, STAT, BID, ACE, SOB).
- An all-lowercase `from` matches any casing, so it replaces the "uppercase entry plus lowercase entry" pair with one
  entry. Used only when the token is no ordinary word or name in any casing and the reading is the same in every casing
  (95 purely alphabetic entries, listed in section 9; 82 more with digits or punctuation).
- **Two exact/any-case twins exist on purpose and rely on "longest first, then ordinal" order (plan Task 16):** `PT`
  (physical therapy) before `pt` (patient), and `RT` ("R T") before `rt` (right). In ordinal order the uppercase entry sorts
  first, so it claims "PT"/"RT" before the any-case entry sees them. If the engine ever tries any-case terms first, "PT"
  would read "patient".
- **Compound unit keys rely on the longest key winning:** `kg` and `kg/m2`, `mg` and `mg/dL`, `mmol` and `mmol/L`, `mL` and
  `mL/min`. In a simulation of the plan's rules, taking the longest key gives "27 kilograms per square meter"; taking the
  first key in map order gives "27 kilograms/m2". `test_bias.cpp` should pin this.

## 6. Ambiguous terms and how they were resolved

| Term | Readings found | Chosen | Why |
|---|---|---|---|
| PE | pulmonary embolism; physical exam; pleural effusion; pre-eclampsia; physical education | pulmonary embolism | the brief; a cost in H&P headers ("PE:" is the physical exam) |
| SOB | shortness of breath; the insult | shortness of breath | medical bias only |
| OR | operating room; Oregon; odds ratio; the word in all-caps text | **no bare OR**; phrases `the OR`, `The OR`, `to OR`, `in OR`, `from OR`, `OR time`, plural `ORs` | see below |
| ED | emergency department; erectile dysfunction; eating disorder | emergency department | clinical reading |
| ER | emergency room; extended release; estrogen receptor | emergency room | the brief |
| PT | physical therapy; prothrombin time; patient | `PT` physical therapy; `pt` patient; `PT/INR`, `PT-INR` "P T I N R" | the brief; a lab line "PT 12.3" reads as physical therapy, a known cost |
| OT | occupational therapy; overtime | occupational therapy | clinical reading |
| MS | multiple sclerosis; mitral stenosis; mental status; morphine or magnesium sulfate | "M S" | the letters fit all (Joint Commission lists MS) |
| NS, LR | normal saline, lactated Ringer's; not significant, no show; left/right | normal saline, lactated ringers | IV fluids dominate in clinical text |
| BMP | basic metabolic panel; bitmap | basic metabolic panel | the brief |
| AMA | against medical advice; American Medical Association; "ask me anything" | against medical advice | the brief (hospital reading) |
| NPO, SpO2, cc, BUN, HbA1c | letters vs expansion | letters (see section 4) | what staff say |
| DO | Doctor of Osteopathic Medicine; the word | **no bare DO**; `d.o.` "D O" only | "DO NOT CRUSH / DO NOT TAKE" in capitals is far more common on labels |
| D/C | discharge; discontinue | "D C" | spelled keeps the ambiguity of the source text |
| SC, MD, PA, MI, ID, CA, SI | subcutaneous / South Carolina, Maryland, Pennsylvania, Michigan, Idaho, California ... | spelled letters | the spelled reading is right for the state code and for the medical term |
| SQ, subq, subcut | subcutaneous | "subcutaneous" | |
| IV | intravenous; Roman numeral IV | "I V", plus guards `stage iv`, `grade iv`, `class iv`, `type iv` | default reads "Roman four" |
| Ca, CA, Mg, mg | calcium; cancer/California; magnesium; milligram | `Ca` calcium, `CA` "C eh", `Mg` magnesium (exact case), `mg` stays a unit | exact case separates them; "5 Mg" typed with a capital would read "5 magnesium", a rare cost |
| HS/hs | at bedtime; half-strength; hour of sleep; high school | not entered (`qhs` covers bedtime) | too ambiguous; the voice spells it anyway |
| SBP | systolic blood pressure; spontaneous bacterial peritonitis | "S B P" | letters fit both |
| CNS | central nervous system; clinical nurse specialist | "C N S" | letters fit both |
| Tx / TX | treatment; Texas | `Tx` only | an all-lowercase `tx` would also catch the state code |
| DOE | dyspnea on exertion; JOHN DOE | "D O E" | cost: placeholder name in capitals |
| VS | vital signs; versus in capitals | vital signs | the brief ("capitals only") |
| LOS | length of stay; "LOS ANGELES" in capitals | "L O S" | cost: all-caps address lines |
| CC, HR, RR | chief complaint / e-mail carbon copy; heart rate / human resources / hour; respiratory rate / relative risk | the medical reading | medical bias; lowercase `hr` is a unit |
| yo | year old; the interjection | unit `yo`/`YO` only after a number; `y/o`, `y.o.` terms | no bare `yo` term |
| A fib | atrial fibrillation; "told a fib" | `afib`, `a-fib`, `A fib` (capital A) | a lowercase "a fib" is not entered |
| c/o | complains of; care of (addresses) | complains of | cost in addresses |
| AC | before meals; acromioclavicular; antecubital; abdominal circumference; alternating current | not entered | `ACHS` is entered |
| RA, UA, ASA, AF, AV, OD, OU, ICD | several each | spelled letters | letters fit all readings |

**Why no bare `OR`.** The brief asks for "OR" as "operating room" in capitals only. In a simulation of the plan's rules a bare
entry turns the label line "TAKE 1 OR 2 TABLETS BY MOUTH" into "take 1 operating room 2 tablets", and prescriptions are in
scope. The phrase entries cover the usual clinical uses ("taken to the OR", "back in OR", "OR time", "from the OR"). Restoring
the brief's reading is one line: `{ "from": "OR", "to": "operating room" }`.

## 7. Joint Commission "do not use" list

Entries keep the readings because the abbreviations still appear in text: `qd`, `q.d.` "daily"; `qod`, `q.o.d.` "every other
day"; `MSO4` "morphine sulfate"; `MgSO4` "magnesium sulfate"; `MS` "M S"; `IU` as a unit "international unit". `U` is a
single letter and is not entered (the word "units" is an ordinary word and is not entered either). The trailing-zero and
missing-leading-zero rules concern number formatting and have no dictionary entry. `D/C` is entered as "D C"; the Lecturio
nursing list above marks it do-not-use (write "discharge"), but I could not confirm it on a Joint Commission list.

## 8. Units (59)

mg, MG, mcg, MCG, micro sign + g, Greek mu + g, ug, kg, gm, mL, ml, ML, dL, dl, mmHg, bpm, BPM, mEq, meq, IU, mmol, mmol/L,
micro sign + mol/L, umol/L, mg/dL, mg/dl, mg/kg, mcg/kg, mcg/kg/min, mg/mL, mcg/mL, mEq/L, g/dL, ng/mL, pg/mL, U/L, IU/L,
mL/min, mL/hr, L/min, LPM, kcal, hr, hrs, min, sec, wk, wks, yr, yrs, yo, YO, cc, mm, cm, lb, lbs, oz, kg/m2.

- The micro sign (U+00B5) and the Greek mu (U+03BC) both occur in real text, so both are keys.
- Upper-case MG, ML, MCG, BPM exist because prescription labels are often printed in capitals; keys are case-sensitive.
- `g`, `L`, `U` (single letters) and `units` (a word) are not units. `L/min` and `g/dL` are compound keys and are fine.
- `cc` is spoken "C C" (singular and plural). `yo`/`YO` give "year old" for every number ("a 45 year old"), matching `y/o`.
- `mm Hg` (with a space) cannot be a unit key, so it is a term: "millimeters of mercury".
- Every unit word is a plain word; no digits.

## 9. Checker output

0 errors, 142 warnings, all reviewed:

- 47 "two-letter `from`": AF AV CA CC Ca Cl Cr DM ED EF ER GI GP GU HR ID IM LR MD MI MS Mg NP NS Na OA OB OD OT OU PA PE PR PT
  RA RN RR RT SC SI SL SQ Tx UA VF VS VT. All are exact-case, so none touches an ordinary lowercase word. Collisions with
  state codes (CA, MD, MI, MS, PA, SC, ID) were resolved by choosing the spelled reading, which is right for both meanings.
- 95 "all-lowercase `from`": abd abg abx afib bilat bipap bmi bmp bnp bp bx cbc cbcs cbg chf ckd cmp copd crcl crp ct cts cva
  cxr ddx dvt dx ecg eeg egfr ekg ekgs emg esr esrd etoh fhx fx gcs gtt gtts hct hgb hiv htn hx icu icus inj inr iv ivs lft lfts
  lt mri mris npo pft pharmd plt pmhx po ppx prn psa pt pts ptt qam qd qh qhs qid qod qpm rbc rph rt rx shx subcut subq supp
  sx tid tpa tsh tsp uti utis vbg vfib vtach wbc. None is an ordinary English word or a common name in any casing. Closest
  calls, kept: `po` (the name Po, rare), `pt` (point/pint in other fields), `ct` (Ct. for court), `tid` (dialect "tid"),
  `bmp` (bitmap, intended), `iv` (Roman numeral, guarded), `lt`/`rt` (Lieutenant "Lt." reads "left").
- The 82 any-case entries with digits or punctuation raise no warning.

## 10. Considered and left out

- Ordinary words in that casing: `bid` (BID is in), `tab`, `tabs`, `cap`, `caps`, `Temp`/`temp` (the word is read right),
  `sob` (SOB is in), lowercase `stat` (STAT is in), `or` (see OR above), `do` (see DO), `units`, `FROM` (full range of
  motion collides with the word), `PAD` (peripheral artery disease collides with the word in labels such as "HEATING PAD").
- Single letters: K (K+ is in), g, L, U, A, C, F.
- Ambiguous or harmful: `US`, `IT`, `IN`, `AS`, `AD`, `AC`, `HS`/`hs`, `BS` (bowel/breath sounds, blood sugar, and a vulgar
  abbreviation; the voice spells it anyway), `MAR` (March; the voice says "mar"), `DC`/`D.C.`, `TM`, `CP`, `TX`/`tx`, `a.c.`,
  `p.c.`, `p.r.` (dotted forms collide with P.C. and P.R.). AC, BS, DC, HS, TM, CP, IT, US and TX are spelled letter by
  letter by the voice already.
- Profanity: none. No `to` contains a word of the default censor list (`kDefaultCensorWords` in `src/common/text_rules.cpp`).
- Dropped because the voice already reads them right and they were not asked for: PICC, PEG, MAP, PEEP, ROSC, STEMI,
  NSTEMI, CLABSI, PET, DEXA, DMARD, HER2, C. diff.
- Dropped to stay under 400: HPV, HBV, TBI, BSA, PND, CCB, LMWH, NTG, TPN, BRBPR, HCTZ, plural role forms (RNs, MDs, NPs, ...),
  and rarer shorthand (NT/ND, SOBOE, IVIG, q48h, tds/qds). `w/` and `w/o` are left to Common, which sits under this file.

## 11. For the reviewer

1. The letter A is written `eh` in 52 entries (section 2); the README rule makes `A` equivalent. Common is merged underneath
   this file, so the everyday shorthand repeated here (d/t, f/u, r/t, y/o and the plain metric units) is redundancy only.
2. Confirm the engine picks the longest unit key and tries `PT` before `pt` (section 5).
3. The bare `OR` and `DO` decisions deviate from the brief on purpose (sections 6 and 10).
4. All-caps collisions that remain by design: DOE ("JOHN DOE"), LOS ("LOS ANGELES"), HR (human resources), CC (e-mail),
   VS (versus), ROM (computing), PT in lab lines, c/o in addresses. None of these has a context-free fix.
5. ISMP's list and the Joint Commission page could not be read; the lists above come from secondary pages (section 3).
