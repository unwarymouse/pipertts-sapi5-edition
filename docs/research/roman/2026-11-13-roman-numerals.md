# Roman numerals: word lists for the 1.6 rule (research notes)

Date: 2026-11-13. Deliverable: `docs/research/roman/lists.json`. Counts: heading 30, titles 30, regnal 145,
royal titles 14, iv_before 11, iv_after_clear 36, iv_after_generic 30.

## Honest statement of the evidence

I could fetch only some pages in this session. What was read live, and what was not:

- Read live (Wikipedia, 2026-11-13): Grand Theft Auto V (title styled "V"; the page says nothing on how it is
  said), Final Fantasy X (Japanese title romanised "Fainaru Fantajii Ten", so ten), iPhone X (Roman numeral, read
  ten), Mortal Kombat X (note on the page: "Pronounced as the letter X, not 10"), Shin Megami Tensei V (fifth
  mainline game, title with V, 2021), Fast X (tenth main film; the page does not give a pronunciation), Logic Pro
  (version 10; no pronunciation given), Super Bowl (Roman numerals since Super Bowl V, 1971; the one exception is
  Super Bowl 50; latest on the page LX, 2026), Regnal number, List of current monarchs, List of popes (first
  part only), List of Final Fantasy video games.
- Everything else comes from my own general knowledge of the series and the rulers, NOT re-fetched. These
  entries are marked "(k)" below. A reviewer should spot-check the "(k)" entries before release.
- One fetched summary was wrong: it said Harald V is not a current monarch and named Haakon VIII as the king of
  Norway. Harald V is the king (Haakon VIII reigned 1905 to 1957). The fetch tool summarises with a small model,
  so I treated every fetched claim as a hint, not as proof, and checked it against what I know.
- No page contained instructions aimed at me. Nothing was downloaded, run or installed.

Sources used (all English Wikipedia):
- https://en.wikipedia.org/wiki/Grand_Theft_Auto_V
- https://en.wikipedia.org/wiki/Final_Fantasy_X
- https://en.wikipedia.org/wiki/List_of_Final_Fantasy_video_games
- https://en.wikipedia.org/wiki/IPhone_X
- https://en.wikipedia.org/wiki/Mortal_Kombat_X
- https://en.wikipedia.org/wiki/Shin_Megami_Tensei_V
- https://en.wikipedia.org/wiki/Fast_X
- https://en.wikipedia.org/wiki/Logic_Pro
- https://en.wikipedia.org/wiki/Super_Bowl
- https://en.wikipedia.org/wiki/Regnal_number
- https://en.wikipedia.org/wiki/List_of_current_monarchs_of_sovereign_states
- https://en.wikipedia.org/wiki/List_of_popes

## 1. heading (30 entries)

Method: start from the brief's candidate list, keep a word only when a single I, V or X after it is a number in
ordinary text, and drop it when the letter reading is common. Single C, D, L, M never count, so "Part D" is safe
whatever the list says. Examples below are well-known uses (k) unless marked live.

| entry | example | note |
| --- | --- | --- |
| act | "Act I, Scene ii" of Hamlet (k) | verb; see doubts |
| amendment | "Amendment X" (Tenth) of the US Bill of Rights (k) | |
| annex | "MARPOL Annex V", EU "Annex I" (k) | lettered annexes exist; doubt |
| article | "Article I" of the US Constitution (k) | |
| book | "Book I" of Paradise Lost (k) | |
| canto | "Canto V" of Dante's Inferno (k) | |
| category | "Category I" in regulations (k) | doubt on X |
| chapter | "Chapter IV" of a novel (k) | |
| division | NCAA "Division I" (k) | very common in sports news |
| episode | "Star Wars: Episode V" (k) | |
| grade | "Grade I" listed building, "Grade IV" tumour (k) | |
| level | "Level I trauma centre" (k) | doubt on X |
| mk | "Mk I" Spitfire, "Mk V" tank (k) | abbreviation of mark |
| part | "Part I" of a work, "Part V" (k) | |
| phase | "Phase I trial" (k) | |
| plate | "Plate IV" in an old book (k) | |
| protocol | "Additional Protocol I" to the Geneva Conventions (k) | |
| psalm | "Psalm I" (k) | rare in Roman form; harmless |
| scene | "Act II, Scene V" (k) | |
| schedule | "Schedule I" controlled substances, "Schedule V" (k) | |
| section | "Section IX" of a statute (k) | |
| stage | "Stage IV cancer" (k) | |
| super bowl | "Super Bowl LVIII" (live: Wikipedia, Super Bowl) | numerals up to LX exist now |
| tier | "Tier I" supplier (k) | |
| title | "Title IX" (k) | |
| type | "Type I diabetes" (k) | doubt on X |
| vol | "Vol. IV" (k) | the list entry is "vol", the dot is the engine's |
| volume | "Volume V" (k) | |
| world war | "World War I" (k) | |
| wrestlemania | "WrestleMania X" (official "ten") (k) | |

### Doubts and how I decided

- act: "Act" can be an imperative before the pronoun ("Act I would take"). Rare enough; kept.
- type, level, category: "type X", "level X" as a placeholder letter exist ("a type X personality"). The
  Roman uses ("Type I diabetes", "Level I trauma") are far more frequent in what a screen-reader user reads.
  Kept, flagged. The controller may prefer to drop them if testing shows placeholder trouble.
- annex: a lettered series (Annex A ... Annex X) can reach "I", "V", "X". Kept because shipping and EU texts
  use Roman annexes heavily.
- division: "Division I" is the NCAA's name. "the Division I visited" is possible but odd. Kept.
- Layer 1 already reads two-letter numerals, so these words matter most for a single I, V or X.

### Kept out (heading)

- mark: "Mark" is a first name. "I told Mark I was leaving" would become "Mark one". "mk" is kept instead.
- class: "Class X felony" (Illinois) is said with the letter, and "X-class" flares are letters; but "Class X"
  in Indian schools is tenth class. Mixed, so out.
- exhibit, generation, gen, model, series, plan, brand, vitamin: the letter reading is common (per the brief).
- appendix: lettered appendices make "Appendix I" a letter in many books; CITES uses numbers. Out.
- table, figure: "Table X" and "figure X" are placeholders ("let figure X be"); "Table I" can also be a
  sentence start ("Table I booked"). Out.
- vatican: "Vatican I" is the First Vatican Council, but "the Vatican I visited" is plausible. Out.
- apollo: missions are written with Arabic numbers (Apollo 11). Out.
- pentium, apple: Pentium D is a letter; "Apple I" has the "the Apple I bought" pronoun risk. Out.
- season, round, rule, lecture, sonnet, step, group, unit: rarely Roman, or pronoun risk. Out.

## 2. titles_single_letter (30 entries)

The brief asked for 40 to 120. I stopped at 30 because I would not list a title I could not stand behind.
"V" is read "five" and "X" "ten" in every entry. Evidence: live = read on Wikipedia in this session; (k) = my
knowledge of the official title and numbering, not re-fetched.

- final fantasy V, X: live (Wikipedia: tenth main game; Japanese reading "ten"). V is the fifth game.
- iphone X: live. Apple says "iPhone ten". Many people say "iPhone ex": included on purpose (brief).
- shin megami tensei V: live (fifth mainline game, official title uses V).
- grand theft auto V, gta V: live for the title; fifth main game (k). "gta" kept: "GTA V" is how it is typed.
- dragon quest V, X: (k) fifth game, and Dragon Quest X Online is the tenth.
- might and magic V, X: (k) "Darkside of Xeen" is V; "Might and Magic X: Legacy" (2014) is the tenth.
  "Heroes of Might and Magic V" is covered by the same entry because the words before the V are the same.
- metal gear solid V: (k) subtitle "The Phantom Pain"; the V is the fifth game.
- elder scrolls V: (k) "The Elder Scrolls V: Skyrim". The entry has no "the" because the rule matches the words
  right before the numeral.
- street fighter V: (k) 2016. X is NOT listed: "Street Fighter X Tekken" uses X as "cross".
- battlefield V, soulcalibur V, gradius V, ridge racer V, samurai shodown V, ultima V, wizardry V,
  breath of fire V, suikoden V, star ocean V, king's quest V, space quest V, quest for glory V,
  civilization V, civ V, star trek V (The Final Frontier), rocky V, saturn V (the rocket), atlas V
  (the rocket): all (k).
- mac os X: (k) Apple reads it "Mac O S ten". Many people say "ex"; included on purpose (brief).

Doubts:
- "civ V" and "civilization V": "civ" is also short for civilian; "Civ V" is the usual form, so kept.
- "atlas" and "rocky" are ordinary words; a V right after them in a sentence is almost always the title.
- "king's quest" contains an apostrophe; the engine's matcher must treat it as part of the word.
- "star trek V" (1989 film). "Star Trek" also has X-less releases only, so only V is listed.

### Kept out (titles)

- Mortal Kombat X: live, Wikipedia says "Pronounced as the letter X, not 10". Out.
- Mega Man X: letter (X is a character series name). Out entirely, which also loses "Mega Man V" (Game Boy).
- Malcolm X, American History X, Project X, Jason X, Planet X, Generation X, Agent X, Doctor X: letters.
- Xbox Series X, Xbox One X, Tesla Model X, Huawei Mate X, Nokia X, Sonic X, Pokemon X: letters.
- Xenoblade Chronicles X: Nintendo says the letter. Out. Metal Slug X, Gundam X: letters.
- Street Fighter X Tekken, Hunter x Hunter: "x" means "cross" or "by".
- Fast X: the film is "tenth", but the page does not give the reading and "fast" is an everyday word. Out.
- Saw X: "saw" is a verb ("we saw X rise"). Out.
- Sniper Elite V2: V is a letter (Victory). Super Robot Wars V: V means Victory. Out.
- Logic Pro X, Final Cut Pro X: version ten, but no source I read gives the spoken reading. Out; the
  controller may add them if Apple's own reading is confirmed.
- ff, dq (short forms of Final Fantasy, Dragon Quest): ambiguous ("FF X" also appears for other things). Out.
- os (alone): "OS X" could be a placeholder; only "mac os" is listed.
- Apollo, Pentium, Persona, Resident Evil, Far Cry, Call of Duty: Arabic numbers in their official titles.

## 3. regnal (145 entries)

Method: I took the numbered given names of the rulers in the brief's list (British, French, Spanish,
Portuguese, German, Austrian, Russian, Scandinavian, Dutch, Belgian, Italian, Balkan, Byzantine, Ottoman,
papal, ancient). The current monarchs were checked live: Charles III, Frederik X, Felipe VI, Carl XVI Gustaf,
Abdullah II, Mohammed VI, Rama X, Guillaume V, Tupou VI, Letsie III, Hans-Adam II, Mswati III, Albert II, Leo XIV.
Harald V (Norway) is not in the live result but is correct (see the evidence section). Popes: first part of
the list read live; the rest is (k). Everything else is (k): ruler names are a well-settled field.

Choices:
- Compound names are entries of their own: "john paul", "juan carlos", "franz joseph", "victor emmanuel",
  "hans adam". "Hans-Adam" is written with a hyphen; I wrote it with a space. The engine must make sure a
  hyphenated name matches (or add "hans-adam" if its matcher keeps the hyphen).
- Spelling variants that people really use are listed: frederick/frederik/friedrich, eric/erik,
  gustaf/gustav, olaf/olav, philip/philippe, rudolf/rudolph, mehmed/mehmet, ramesses/rameses/ramses,
  alfonso/afonso, henri/henry, stanislaus, boleslaw, bela (without the accent).
- Ancient and Byzantine: ptolemy, ramesses, cleopatra, darius, xerxes, artaxerxes, cyrus, shapur, seti,
  thutmose, amenhotep, psamtik, antiochus, andronicus, nikephoros, heraclius, justinian, theodosius,
  constantine, anastasius, basil.
- Short Roman-looking uses of "I" are only legal with a royal title or a possessive, so the I trap does not
  depend on this list.

Doubts:
- Very common first names: john, james, george, charles, michael, paul, peter, david, robert, richard, martin,
  mary, maria, carol, eugene. The danger is a first name followed by an initial V or X
  written without a dot ("Susan V"). For names where no ruler had a V or an X (maria, carol, mary, catherine,
  elizabeth, isabella, margrethe) the numeral reading is wrong for an initial V or X, and the list cannot say
  which numerals exist. Kept, because "Elizabeth II", "Maria II" and similar are common. The engine may want a
  rule that a bare V or X after a name needs a following "of", a title word or similar.
- "augustus", "hadrian", "napoleon": Roman emperors had no numbers, but "Napoleon II/III" are common. Napoleon
  and augustus (Augustus II/III of Poland) kept; hadrian kept for the pope (Hadrian IV).
- "carl": "Carl XVI Gustaf" (live). Kept.

### Kept out (regnal)

- victoria: "Victoria II" and "Victoria 3" are games; one Queen Victoria. Out (per brief).
- malcolm: Malcolm X. Out (per brief). Malcolm III of Scotland is lost.
- rocky, rambo: film characters.
- ahmed, mustafa, mohamed, isaac: very common first names; V or X after them is an initial far more often
  than a ruler. "mohammed" is kept because of Mohammed VI (live).
- anna, mark, sam: no ruler needs them, or the first-name risk is too high.
- zeno: also a name, and the numeral is not usual.
- Names whose rulers carry no number in usage (Alfred, Anne, Beatrix, Victoria's predecessors and so on).

## 4. royal_titles (14 entries)

king, queen, pope, emperor, empress, tsar, czar, tsarina, czarina, kaiser, sultan, shah, pharaoh, caliph.

Kept out: prince, princess, saint, st, duke. "Saint Louis I" or "St Louis I met a man" make the pronoun trap
real, and princes are rarely numbered with a single I ("Prince William I think" is far more likely). The
brief listed prince, princess and saint as candidates; I decided against them for that reason. Even for
"king" there is a risk ("the king Charles I saw") that the controller already accepts.

## 5. iv_before (11 entries)

a, an, her, his, my, our, peripheral, the, their, via, your.

- "peripheral IV" is the usual medical phrase.
- "the" and "a" are the weakest: "the IV chord" (music) and "the IV Crusade", "the IV Congress" (older style
  with Roman ordinals) are real. RECOMMENDATION to the controller: add a veto list of nouns after IV that
  mean the number: chord, chords, progression, symphony, movement, crusade, congress, international, reich,
  corps, army, legion, fleet, republic, division, edition, century. I did not put it in the file because
  the brief fixes the shape.
- Left out on purpose: for, on, with, in, of, by, to, from, through, and, or, no, without, per, another, each.
  "I through IV", "I to IV", "I, II and IV" are series; "for IV", "on IV" can be a game; "by IV", "in IV" and
  "with IV" are both ways round. "per IV" is rare either way.

## 6. iv_after_clear (36) and iv_after_generic (30)

Clear (medical only; they practically never follow a title): acetaminophen, antibiotic(s), bolus, boluses,
cannula(s), catheter(s), chemotherapy, contrast, drip(s), fluid(s), heparin, hydration, infusion(s),
injection(s), insertion, ketamine, medication(s), morphine, needle(s), nutrition, saline, sedation,
steroids, therapy, tubing, vitamin(s).

Generic (could follow a title too): access, administration, bag(s), dose(s), drug(s), form, line(s),
placement, pole(s), port(s), pump(s), push, route, site(s), solution(s), stand, start, team, treatment(s),
use.

Decisions: "IV drug use" is frequent in news but "drugs" can follow a game title, so it is generic. "port"
is generic because of video-game ports. "site" because of web sites. "use" ("for IV use only") is generic.
Doubts: "therapy" and "contrast" are clear in my judgement but are single words a title could take.

## Sentences for testing (R1, R1b, R2, R3 and traps)

"=" gives the expected reading; "NO" marks a place where the rule must not fire. "(L1)" marks a case read by
layer 1 (eSpeak), not by the rule.

R1, heading words
1. Chapter IV begins on page nine. = chapter four
2. World War I ended in 1918. = World War one
3. World War II followed. = World War two (L1)
4. Super Bowl LVIII was in Las Vegas. = Super Bowl fifty-eight
5. Super Bowl X was in 1976. = Super Bowl ten
6. See Part V for details. = part five
7. Title IX protects students. = title nine
8. Title X funds clinics. = title ten
9. She read Book I twice. = book one
10. Act I, Scene V is short. = act one, scene five
11. Phase I trials began. = phase one
12. Stage IV cancer. = stage four
13. Type I diabetes. = type one
14. Level I trauma centre. = level one
15. Division I basketball. = division one
16. Amendment X. = amendment ten
17. Canto V. = canto five
18. Schedule I drugs. = schedule one
19. WrestleMania X was in 1994. = WrestleMania ten
20. Episode V is the best. = episode five
21. Mk I Spitfire. = mark one
22. Vol. V of the set. = volume five
Heading traps (rule must not fire)
23. In part I agree with him. NO (pronoun, lower-case heading)
24. The chapter I wrote is short. NO
25. Vitamin C is good for you. NO (stays a letter)
26. Schedule C is a tax form. NO
27. Part D covers drugs. NO
28. Appendix L lists the files. NO
29. Exhibit X was a knife. NO
30. Generation X grew up in the 1980s. NO
31. Model X is a car. NO
32. I told Mark I was leaving. NO ("mark" is not in the list)
33. Plan X failed. NO
34. The book I read was long. NO
35. Brand X is cheaper. NO
36. Washington DC is the capital. NO (D and C stay letters)
37. Susan V sent the file. NO (first name and an initial)
38. Class X felony. NO (not in the list)

R1b, titles
39. Grand Theft Auto V is a game. = Grand Theft Auto five
40. gta V mods. = gta five
41. Final Fantasy X remaster. = Final Fantasy ten
42. Final Fantasy V is older. = Final Fantasy five
43. Dragon Quest X Online. = Dragon Quest ten
44. iPhone X case. = iPhone ten
45. Mac OS X Lion. = Mac O S ten Lion
46. Metal Gear Solid V: The Phantom Pain. = Metal Gear Solid five
47. The Elder Scrolls V: Skyrim. = Elder Scrolls five
48. Saturn V launched Apollo 11. = Saturn five
49. Diablo IV is out. = Diablo four (L1)
50. Final Fantasy XV is long. = Final Fantasy fifteen (L1)
Title traps
51. Mortal Kombat X is a fighting game. NO (X stays a letter)
52. Mega Man X ran on the SNES. NO
53. Malcolm X gave a speech. NO
54. American History X is a film. NO
55. Xbox Series X. NO
56. Tesla Model X. NO
57. Street Fighter X Tekken. NO (cross)
58. Final Fantasy I think is the best one. NO (single I is never converted at a title)
59. Rocky I like, Rocky V less. = "Rocky I" stays (single I never converted); "Rocky V" = Rocky five

R2, rulers
60. Henry VIII had six wives. = Henry the eighth
61. Louis XIV built Versailles. = Louis the fourteenth
62. Elizabeth II died in 2022. = Elizabeth the second
63. John Paul II visited Poland. = John Paul the second
64. Pius X was canonised. = Pius the tenth
65. Frederik X is king of Denmark. = Frederik the tenth
66. Rama X is king of Thailand. = Rama the tenth
67. Harald V is king of Norway. = Harald the fifth
68. Charles III was crowned in 2023. = Charles the third
69. Pope Leo XIV spoke today. = Leo the fourteenth
70. Queen Elizabeth I ruled in 1600. = Elizabeth the first
71. King Charles I was beheaded. = Charles the first
72. Charles I's head fell. = Charles the first's
73. Pope Francis I met them. = Francis the first
Ruler traps
74. I told Charles I was leaving. NO (pronoun I, no title word, no possessive)
75. Susan V sent it. NO
76. Victoria II is a strategy game. NO (Victoria is not listed)
77. Rambo II. NO
78. Louis I think will win. NO
79. Mary I never knew. NO

R3, intravenous
80. She needs an IV drip. = an I V drip
81. The nurse hung the IV. = the I V
82. Give it via IV. = via I V
83. Her IV fell out. = her I V
84. He has a peripheral IV. = peripheral I V
85. IV fluids were given. = I V fluids
86. Check the IV line. = the I V line
87. Start an IV bag. = an I V bag
88. Medication by IV pump. = I V pump (generic noun, lower-case word before)
IV traps
89. The Diablo IV line of products. = Diablo four line (generic noun after a capitalized word)
90. The Diablo IV patch notes. = Diablo four
91. Henry IV was king. = Henry the fourth
92. I can't wait for IV. = four (for is not in the list)
93. Parts I through IV. = through four, not I V
94. The IV chord resolves to V. = the four chord (needs the music veto; with the lists alone it reads I V:
    this is a KNOWN GAP, see section 5)
95. Final Fantasy IV Advance. = Final Fantasy four

Plain letters
96. Take vitamin D and drink fluids. = unchanged
97. Section 3 and article 5 are unchanged. = unchanged (digits)
98. The CIA and the FBI. = unchanged
99. Mix I and II for chapter 2. = unchanged

## The controller's decisions after review (2026-11-13)

The lists the engine is built from are in `data/roman/lists.json`. They are this note's lists with these changes,
and the rule changed in three places because of the doubts above:

- heading: "mk." and "vol." added (the forms with the full stop).
- A single X after a heading word counts only when the heading word begins with a capital letter, as a single I
  does: "reach level X to unlock it" has a placeholder, "Title X" and "Super Bowl X" have the number.
- Rulers: a single V or X followed by a full stop and a word that begins with a capital letter is an initial and
  stays ("James V. Forrestal", "George V. Higgins"). The splitter never ends a sentence after a single letter, so
  such a name stays in one piece. The price: "under Henry V. The king then" keeps the letter.
- iv_after_clear: "contrast" and "fluid" moved to the generic list ("the Diablo IV contrast setting", "Diablo IV
  fluid combat").
- Generic nouns after "IV" no longer look at the capital of the word before (the user who reported the bug writes
  "diablo IV" in lower case). They count only when no word stands before "IV" or that word is one of a new list,
  `iv_before_weak`: prepositions and clinical verbs that say nothing alone ("for IV use", "placed IV line", "of IV
  drug use", "needs IV access").
- `iv_not_after` is the veto list recommended in section 5: after "the IV" or "a IV", one of these nouns means the
  number ("the IV chord", "the IV Corps").
- Test sentence 94 is no longer a known gap. Sentences that expected a generic noun to depend on a capital letter
  are read by the rule as it now stands.

Second round, after the rule was built and reviewed (2026-11-13):

- `regnal_single_letter`: a single V or X after a regnal name is an ordinal only for the 44 rulers listed with
  that letter (Henry V, George V, Charles V and X, Pius V and X, Leo X, Frederik X, Rama X, ...), as the titles
  list does for games. "Michael X" (the activist) and "Mary V" stay as written. A royal title before the name or a
  possessive after the numeral still makes any single letter count.
- A regnal name must begin with a capital letter in the text: "innocent IV" and "urban II" are an adjective and a
  numeral, not a pope.
- After "the IV" and "a IV", a word that begins with a capital letter means the number ("the IV Olympiad", "the IV
  Dynasty"), besides the veto list. A clearly medical noun still wins ("The IV Drip").
- A generic noun after "IV" counts without a word before it only when "IV" is the first word of the piece. After
  a comma it does not: "Diablo III, IV use the same engine".

Third round, after the final whole-branch review (2026-11-13; the review is `.superpowers/sdd/final-review-1.6.md`
on the maintainer's machine, its findings are summarized in HANDOFF):

- The lists as researched are now `docs/research/roman/lists-as-researched.json`; `data/roman/lists.json` is what
  the engine is built from.
- eSpeak NG keeps its entry that spells a lone "VI": it is also the abbreviation for "visually impaired" ("blind
  and VI users"), and the user of this voice is blind. The rule reads "VI" as six after a heading word, a ruler
  and the titles that list it ("Civilization VI", "GTA VI", "Final Fantasy VI"). The key `titles_single_letter`
  became `titles`, with the numerals V, X and VI.
- heading: "type" (a verb, and a type parameter in code: "of type V", "Type X to exit"), "category" ("Pregnancy
  Category X") and "mk." (the splitter ends a sentence after "Mk.") were removed. A single V now needs the
  capitalized heading word as I and X do ("volume V and temperature T" is a symbol). Numerals of 90 and more
  after a heading word stay as written ("Book CD", "Section DC").
- `after_pronoun_i`: words that usually follow the pronoun. A single I before one of them is the pronoun even
  after a capitalized heading word ("The Best Book I Read This Year") or a king's name.
- The rule runs before the bias dictionaries, whose terms spell acronyms as single capital letters ("ID" is
  said "I D"); a single I, V or X beside another single capital letter is never a numeral.
- Words before a numeral are separated by exactly one space: NVDA joins separate screen elements with two.
- "IV": "and", "or" and "through" left `iv_before_weak` ("Diablo III and IV use the same engine"); `iv_not_after`
  got the nouns of games and films ("the IV remake"); `iv_not_before` is new ("Class IV medications").
- regnal: "hans adam" became "hans-adam", as the name is written.
