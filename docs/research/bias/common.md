# Normalization bias: Common (research notes)

Branch v1.3-bias, researched 2026-10-31. Deliverable: `data/bias/common.json` (format: `data/bias/README.md`).
Common is the default bias and, per the README and `bias.h`, the base that every other bias is merged over. So the rule throughout was:
only well-known shorthand, nothing that can misfire on ordinary text or in the other five fields' text.

## Counts

- Terms: **300**. 213 match any casing (all-lowercase `from`), 87 match one casing only (they contain a capital), 61 end in a dot, 34 carry a `note`.
- By group: chat and texting shorthand 72; office, forms and business shorthand 56; days, months and ranges 42; titles, addresses and citations 36;
  everyday technology and things 36; organisations and places 21; numbers and slash idioms 18; Latin, reference and time 15; units written as terms 4.
- By reading: 86 spelled letters ("F Y I"), 16 words or respellings ("nasa", "jay-peg", "fee-fa"), 198 expansions and the rest.
- Units: **40**. Patterns: `[]`.
- 19 entries spell the letter A with a plain `A` (the engine says it "eh", finding 1). 52 entries only repeat what the voice already says (finding 2).
- `python tools/check_bias.py data/bias/common.json`: 0 errors, 145 warnings (all-lowercase and two-letter `from`s, which the tool asks a human to review; reviewed, see below).

## How the file was built

- Candidates came from the sources at the end. Each was judged on: the reading people use aloud, collisions with other meanings (an all-lowercase `from` also matches the capitals),
  the README case rule and exclusions, and now also the other five fields' text, because Common sits under all of them.
- Every candidate was checked against the shipped voice. I phonemized with the same espeak-ng the product uses (`en-gb-x-rp`, through the `piper` Python package; its `en_dict`
  is byte-identical to the one in `dist\stage` and in the installed product, and both call `espeak_TextToPhonemesWithTerminator` the same way). For each `from` I compared the voice's own
  reading with the reading of the `to` in six contexts (alone, "see X", mid-sentence, sentence start, an ALL CAPS sentence, lower case, plus the other casings an entry matches).
- Policy that came out of those tests: an entry is in when the voice reads the original wrongly, poorly or only in some contexts, or when the field reading is an expansion
  (btw -> by the way), or when it is in the brief's scope list (or as common as one that is) and cannot do harm (the 52 "insurance" entries).
- A small emulator of the README matching rules ran about 35 test sentences (it caught the "VS Code" misfire). A simulation of `merge_bias` against all five field files
  (longest `from` first, then ordinal order, same `from` -> the field wins) found one real conflict, `PO` (see below); everything else sounds the same or does not overlap.
- A false-hit scan: the dictionary (terms by the README rules, units after a number) was run over 2.5 MB of local prose (the Python 3.10 language reference, the NVDA user guide, key commands and change log, this project's docs
  and research notes, espeak-ng's docs). 65 entries fired and nothing surprised: the odd hits were code (`doctest::Approx(`, the resource ids `IDC_TABS`, `ORT_ZIP`, `n(ext)`, the phoneme code `smh` in espeak's docs, "VS's").
- Windows' dictation recognizer was used as a second pair of ears on the installed Piper voice for finding 1.

## Findings for the engine (read first)

1. **A lone capital A is not said as a letter** (settled in the README and `parse_bias`: a standalone `A` in a `to` is spoken "eh"). Evidence, for the record: espeak-ng reads a single `A` inside a clause as the article
   (rule `_) a (_`, weak vowel); only at the end of a clause, before a hyphen or before a digit is it "ay". "Please reply A S A P now" is phonemized "ar S uh P", "F A Q" "F uh Q", "U S A" "U S uh", "five A M"
   "five ar M", in en-us, en-gb-scotland, en-029 and the others; on the installed voice Windows' recognizer hears "A S A P" as "recipe" and "eh S eh P" as "asap". `ay` is no cure (it is said "eye").
   This file writes a plain `A` in 19 entries (AARP, ACLU, ADA, ATM, CIA, ETA, NCAA, USA, YMCA, a.m., afk, asap, faq, lmao, lmfao, m&a, n/a, q&a, tba). `uefa` is respelled "yoo-eh-fa" because the mapping only touches a capital A.
2. **Spaced letters are separate words** (each with primary stress), a little choppier than espeak's own spelled acronym. For acronyms the voice already spells correctly in every context tested an entry adds nothing,
   so the long list of those is left out (below). The 52 that stay are almost all in the brief's scope list (cheap insurance; delete them for a leaner file): ATM, CIA, EU, FBI, HR, ID, PR, UK, UN, USA, VS Code (protective),
   a.m., afk, asap, bbc, bcc, cc, cd, ceo, cfo, cnn, diy, dm, dvd, fyi, gg, gif, gl, gps, hd, hf, html, jpeg, mp3, nasa, nato, ok, omg, p.m., p.s., pc, pdf, pm, rsvp, tba, tbd, tldr, tv, url, usb, wifi, wtf.
3. **espeak's "spell short capital words" rule needs enough lower case around the word.** Alone, in a short clause ("see FAQ") or in an ALL CAPS line the voice says FAQ "fak", EPA "epa", TSA "tsa", UAE "yoo-ee",
   AKA "akka", AD "ad", ADA "ayda", ETA "eeta", USPS "usps", AARP "arp", ACLU "uh-cloo" (and says PIN "P I N" in a sentence but "pin" alone). That is why capitals-only entries still earn their place for the words that look pronounceable
   (FAQ, ETA, ADA, USPS, AARP, ACLU, NCAA, YMCA).
4. **Dotted entries and the sentence splitter.** `bias.cpp` keeps a sentence-final full stop ("pears, etc." -> "pears, et cetera."), but `text_split.cpp` has already ended the piece at "Sept." because only single letters and
   mr, mrs, ms, dr, st, vs, etc, no, prof, sr, jr, inc, ltd count as abbreviations. So "Sept. 5", "Capt. Hook", "Gov. Kim", "Fig. 3", "Vol. 2", "approx. 5 km", "tel. 555" still get a pause after the expanded word, as today.
   Suggest adding to that list at least: capt, lt, sgt, gov, sen, rep, mt, fig, figs, vol, pp, apt, ave, tel, ext, approx, and the month and day forms when a number follows.
5. **The 3-digit number rule and emergency numbers.** "911" becomes "nine eleven" and "999" "nine ninety nine". The file has six two-word entries ("call 911", "dial 911", "call 999", "dial 999", "call 112", "dial 112"),
   not bare numbers, so "911 Park Avenue" or "Room 112" keep the number rule. Letter grades are left out: the voice says "A+" as "uh plus" and drops the minus of "B-"; a one-letter `from` plus a sign breaks the
   single-letter exclusion. An engine rule (capital A to F followed by + or -) would do it.
6. **Format limits.** `from` cannot hold `:` `;` `@` `(` `)` `<` `>`, so these are impossible: `re:` (and `re` alone would hit "re-enter"), `tl;dr` (the file has `tldr`), `401(k)` (the file has `401k`), `<3` and every emoticon.
   `tools/check_bias.py` also rejects a unit key with a space, so `fl oz`, `sq ft` and `sq mi` are terms ("fluid ounces", "square feet", "square miles"; `1 fl oz` has its own singular entry), while `sqft` is a unit.
7. **Order and units.** Units run before terms and patterns, and an amount with a currency sign is left to the money pattern. None of the 40 unit keys can join a digit to form another word
   (no `st`, `nd`, `rd`, `th`; the Military notes found `rd` turning "3rd" into "3 roads"). `am`/`AM` are not unit keys: the voice already says "5 AM", "5 am", "5:30 AM", "5am", "5 a.m." as "A M" (tested).
8. **Common under the money pattern.** Terms run before patterns, so a `4k` term (TV resolution) would have turned "$4k" into "$four K" before Financial's money pattern saw it. `4k` is therefore not in the file (the voice says "four K" anyway);
   `401k` is, and it keeps the pattern off "401k" as the engine docs intend.

## Reading conventions chosen

- **Spell** (capitals, single spaces) what people say letter by letter: lol, rofl, omg, wtf, omfg, lmao, lmfao, dm, pm, fyi, tldr, rsvp, tbd, tba, cc, bcc, pov, tgif, eod, eom, ooo, pto, afk, asap, hd, tv, pc, usb, url, pdf, html, gps, iq, vip,
  ceo, cfo, itv, uk, eu, un, usa, cia, fbi, bbc, cnn. Wiktionary lists the letter reading first for LOL, ROFL, FAQ, URL, AKA, OMG, tl;dr, DIY, UFO (ASAP lists both "ay-sap" and the letters; the README names "A S A P").
  `lol` is "L O L", not "lawl". The laughter and swear initialisms are letters only; the product's swear filter lists only the spoken words, so letters never trigger it, and no `to` word is on that list (checked).
- **Word** (lowercase, as the voice should say it): nasa, nato (en_list has both), wifi ("why-fy"), gif (hard g: Merriam-Webster and Oxford list it first, per Wikipedia; Cambridge American lists only it), pin, zip.
  Respelled where the voice's rules get it wrong: yoo-nes-ko, fee-fa, yoo-eh-fa (`ay` is said "eye"), oh-pek, fee-ma, jay-peg, high fie, low fie, mac O S, chat G P T.
- **Expand** what is only a written shortening of a phrase: btw, imho, tbh, afaik, afaict, iirc, brb, ttyl, omw, idk, smh, fwiw, ikr, irl, lmk, hmu, jsyk, ymmv, icymi, otoh, thx, pls, ppl, b/c, w/, w/o, fwd, attn, approx and all titles, address,
  month and day forms. Latin: e.g. "for example", i.e. "that is" (Wiktionary: letters or "that is"; the phrase is clearer), etc. "et cetera" ("ek cetera" is proscribed), viz. "namely", vs "versus", a.k.a./aka "also known as".
  Apostrophes are used in `to` ("I don't know", "you're welcome").
- `n/a` is spelled "N A" on purpose: it means "not applicable" or "not available".
- Numbers in `to` are words; video sizes are said the way people say them ("ten eighty P"); `24/7` "twenty four seven"; `9/11` "nine eleven"; `she/her` "she her".
- Days and months: capitalised exact-case forms (so names and words are left alone), AP-style dotted forms too, and ranges (`mon-fri` "Monday to Friday", `sat/sun` "Saturday and Sunday").
- Units use British "-metre/-litre" as in the README example; the voice says "kilometre" KIL-o-mee-ter and "kilometer" ki-LOM-i-ter, both heard in English, and "-metre" matches centi- and milli-.
  NIST SP 811 forbids sec, mins, hrs, cc and the like in SI writing and wants "per" instead of a slash; people write them anyway, which is why they are keys here ("km/h" -> "kilometre per hour").
  The voice already says lbs, tbsp, Tbsp as words, so those are not keys.

## Ambiguous terms and how they were resolved

- **Left out because Common is the base of every field**: `imo` (International Maritime Organization: Engineering and Military text), `ngl` (natural gas liquids: Engineering, Financial), `nvm` (the Node version manager, NVM memory: Computers),
  `sry` (the SRY gene: Medical). The chat senses are real, but a base file cannot say "in my opinion" over a maritime regulation. The voice's "I M O", "N G L", "N V M" are understood. `imho` has no other meaning and stays.
  Kept with a collision note or none: `thx` (THX the sound brand), `otw`, `tbh`, `ok` (Oklahoma, which the voice already says "okay").
- **PO**: first written as `P O`, then removed: Medical has `po` "by mouth" (any casing), and an exact-case `PO` sorts ahead of it, so Medical would have lost its reading. **np**: left out (NP-hard, numpy's `np`, nurse practitioner, noun phrase, national park).
- **idc**: only `IDC` (the research firm, "I D C"); the voice says lowercase "idc" as "eye-dk", but expanding it would break "IDC reports". **tia** (also the mini-stroke), **nbd** (no big deal or next business day), **wyd** (World Youth Day),
  **rn** (RN nurse), **ty** (a first name), **bc** (British Columbia, before Christ), **bf/gf**, **gtg** (good to go), **bbl** (barrel), **cya** (cover your ...), **msg** (MSG monosodium glutamate): left.
- **pm**: always "P M" (afternoon, prime minister, private message, project manager are all spelled). `am` is left to the voice ("I AM" in capitals must not change).
- **who**: bare `WHO` is left (ALL CAPS text such as "WHO WE ARE" would turn into letters). `the WHO` and `The WHO` are the safe cases (the voice says "the who"). **us, it, or, in, am, ac**: left (words in capitals; for AC people say "A C" for both air conditioning
  and alternating current, which the voice does; "air conditioning" would misfire on "AC adapter"). `ID` and `PIN` are in as capitals only (lower case "id" is a word); `PIN` is "pin" as people say it.
  **ie / eg**: the voice says "I E" and "for example" already; `ie` would also hit Internet Explorer.
- **vs**: "versus"; the longer `VS Code` entry protects Visual Studio Code. **cf.**, **q.v.**, **ibid**: the voice's letters or word are as good as any. **est.** (established, estimated, EST), **no.** (the word; AP also writes "No. 1"), **ca.** (CA = California), **c.** (single letter): left.
- **Days and months**: left out `Jan`/`Jan.` (a first name), `Jun`, `Mar` (a word and a name), `Sun` (a surname and the Sun), `Thu` (a Vietnamese given name), `May`; `Dec` only with the dot (Ant and Dec).
  `Wed` and `Sat` are words in lower case, so only the capitalised forms are in (a sentence that starts with the verb "Sat ..." is the rare misfire). `Mon` could meet "Mon Dieu" in French quotes; accepted.
  `APR`, `OCT`, `SEP` (annual percentage rate, optical coherence tomography, SEP-IRA) are not matched because the entries are capitalised, not capitals.
- **Titles**: `Dr.`, `Mr.`, `Mrs.`, `Inc.`, `Ltd.` are read correctly by the voice. `St.` (saint or street), `Co.` (company or county), `Col.` (colonel or Colossians), `Rev.`, `Gen.`, `Hon.`, `Ft.` (fort or feet in Title Case): left.
  `Mt.` only with the dot (`Mt` alone is the megatonne). `Sr.`/`Jr.` are exact-case, so J.R. Smith ("JR") is untouched.
- **ICE** (14 meanings on Wiktionary), **ASEAN**, **USCIS**, **SCOTUS/POTUS** (the voice is fine): not added.
- **Units**: `in`, `m`, `l`, `L`, `g`, `s`, `h` (words or single letters), `pt` (pint or point: "12 pt" fonts), temperatures and `%` (README) are left out. `Tbsp`, `lbs`, `tbsp` already read well.
- **Profanity**: nothing profane is spoken. `stfu`, `gtfo`, `ffs`, `fml` are not in the file: the voice already spells them.
- **Dotted entries**: `etc` and `etc.` (and the similar pairs) are both in, so the dot is eaten when it belongs to the abbreviation and nothing is left over when it is missing.

## Left out on purpose because the voice is already right

- Acronyms with an A that are not in the scope list and that the voice says right in every context tested: AI, AD, A.D., ADHD, CPA, DNA, FDA, GPA, MBA, NSA, U.S.A. Also EPA, TSA, UAE, DEA: right in normal text, wrong only alone or in ALL CAPS.
- Other acronyms right in every context tested and not in the scope list: B.C., BC, BST, CDC, CDT, CET, CST, DC, DHS, DOJ, EDT, EST, GMT, IRS, MDT, MST, NHS, PDT, PS, PST, USSR, UTC, b&b, bff, bmi, bmw, bogo,
  cbs, cio, cpr, cto, d.c., dept, dhl, dvr, e.u., espn, et al, fomo, ftp, gdpr, glhf, gpt, hbo, hdmi, hdtv, his/her, hiv, http, https, i.d., ibm, ios, ip, isp, jk, kfc, lcd, lgbt, lgbtq, llc, llp, ltd, mms, mp4,
  msrp, mtv, n.b., nb, nbc, nfc, npr, nsfw, ocd, ocr, p.o., p.p.s., pbs, phd, plc, ptsd, qr, r.i.p., sci-fi, sms, suv, tbc, tmi, u.k., u.n., u.s., ufo, usb-c, vcr, vpn, vr, wfh, wth, www, yolo, 8k, 4k, the time zones.
  Wrong only alone or in ALL CAPS and dropped as marginal: NIH, NYC, UPS.

## Judgement calls worth a second look

1. Expanding chat shorthand (btw, tbh, brb ...) instead of spelling it: matches the README's example, but "B T W" is also what some people say.
2. Dropping `imo`, `ngl`, `nvm`, `sry` and keeping `thx`: the base-of-everything rule, not the chat frequency, decided it.
3. Excluding `np`, bare `WHO`, `PO`, `4k`; adding `the WHO`, `VS Code`, `IDC`, `NGO` (capitals only) as guarded entries.
4. `i.e.` "that is" and `aka` "also known as" replace readings that were acceptable ("I E") or wrong ("akka").
5. Capitalised-only weekdays and months, with `Jan`, `Jun`, `Mar`, `Sun`, `Thu`, undotted `Dec` left out.
6. The 52 insurance entries (including the A ones, which the engine's "eh" mapping makes safe).
7. The emergency-number and pronoun entries (`call 911`, `she/her`): small, but outside the usual "abbreviation" idea.

## Sources

Read for the lists and meanings (web pages are data; nothing was run or downloaded):
- https://en.wikipedia.org/wiki/SMS_language and https://en.wikipedia.org/wiki/List_of_internet_slang_phrases (chat shorthand)
- https://www.heymarket.com/blog/text-abbreviations-guide, https://www.grammarly.com/blog/acronyms-abbreviations/texting-abbreviations/ (popular text, personal and business abbreviations)
- https://www.yourdictionary.com/articles/email-abbreviations, https://en.wikipedia.org/wiki/List_of_email_subject_abbreviations (e-mail shorthand; the prefixes keep their colon, which `from` cannot)
- https://en.wikipedia.org/wiki/List_of_Latin_abbreviations, https://en.wikipedia.org/wiki/Acronym (Latin forms; acronym versus initialism, JPEG and CD-ROM said partly as words)
- https://en.wikipedia.org/wiki/JPEG, https://en.wikipedia.org/wiki/GIF, https://en.wikipedia.org/wiki/Wi-Fi, https://en.wikipedia.org/wiki/ZIP_Code, https://en.wikipedia.org/wiki/Ms.
- Wiktionary (https://en.wiktionary.org/wiki/ plus the term) for how each is said: ASAP, LOL, ROFL, FAQ, URL, AKA, PIN, Wi-Fi, UNESCO, NATO, NASA, DIY, FIFA, UEFA, OPEC, FEMA, UNICEF, OLED, UFO, FOMO,
  OMG, WTF, AARP, NCAA, ICE, etc., e.g., i.e., tl;dr (btw, fyi, imo, tbh, idk, smh, RSVP, N/A, ACLU, YMCA, ZIP list no pronunciation)
- https://editorsmanual.com/articles/time-using-am-pm/ (a.m. and p.m. forms)
- https://wjea.org/wp-content/uploads/2014/02/WJEA-AP-Style-Cheat-Sheet.pdf (AP: dated months and dotted forms, days not abbreviated, a.m./p.m., "No. 1"; this sheet still has the older six-letter rule.
  The current list Jan., Feb., Aug., Sept., Oct., Nov., Dec. comes from web-search summaries of several university AP sheets, not from the Stylebook itself)
- https://www.nist.gov/pml/special-publication-811, https://www.nist.gov/physical-measurement-laboratory/nist-guide-si-chapter-6 and https://www.nist.gov/physical-measurement-laboratory/nist-guide-si-chapter-9 (abbreviations not allowed, "per", plural names)
- Not usable: Merriam-Webster and Oxford Learner's (HTTP 403), the Chicago Manual of Style Q&A (needs a login), the NIST Handbook 44 appendix PDF (unreadable), four university AP sheets (certificate or 404 errors) and one AP PDF that could not be decoded.

Local data used for the checks (read only): `research\refs\espeak-ng` (en_list, en_rules, translateword.c), LibreOffice's en_US and en_GB hunspell lists and RHVoice's `vocab.txt` (to confirm no all-lowercase `from`
is an ordinary word; the hits were abbreviations such as attn, approx, pkg), `src\common\bias.h` and `bias.cpp`, `tools\check_bias.py`, `text_rules.cpp` (swear list, number rule), `text_split.cpp` (sentence splitter),
the other five dictionaries and notes (merge conflicts), the installed Piper TTS voice and Windows' dictation recognizer.
