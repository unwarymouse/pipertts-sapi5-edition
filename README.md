# Piper TTS for Windows (SAPI 5 edition)

## What it is

Piper TTS adds a voice called "Piper TTS" to every Windows program that uses SAPI 5 voices: the Speech
control panel, screen readers such as NVDA, reading programs such as Balabolka, and many games. The voice
is spoken by Piper, a neural text-to-speech system that runs on your own computer and needs no internet
connection, and Piper TTS is free software under the GNU GPL v3.

<a href="docs/screenshots/voice-tab.png"><img src="docs/screenshots/voice-tab.png" alt="The Voice tab of Piper TTS Voice Settings" width="526"></a>

## What's new

**1.7.2**

- The Speed slider moves in even steps of 0.1×, from 3.0× slower to 3.0× faster: 1.1×, 1.2×, 1.3× and so on. Before,
  each notch was about 12 % and the label jumped from 1.2× to 1.4×. Your saved speed is kept, rounded to the nearest
  step. Arrow keys move 0.1×, Page Up and Page Down 0.5×.
- The source code is a separate download, `PiperTTS-Source-1.7.2.zip`, beside the installer, and is no longer
  installed in the `source` folder of the install folder. Setup removes the old copy and the folder.

**1.7.0**

- Letters of a script the voice cannot read are named once. A file name such as
  "Valis III(ヴァリスⅢ)-Grames(グラメス).ogg" is "Valis three (Japanese letters three) Grames (Japanese
  letters) dot ogg": 1.6.0 said "Japanese letter" for every single character. The same for Chinese, Thai,
  Hebrew, Arabic, Cyrillic, Greek and others ("Привет мир" is "Cyrillic letters"). English voices only, with
  no box in the settings window; a hidden switch turns it off (see "Letters of another script" under Speech
  text tab).
- The Roman numeral characters (Ⅰ to Ⅻ and their small forms, single characters that look like "III") are
  read as their number; 1.6.0 said "letter two one six two".
- Setup no longer puts the included voice, Northern English Male, back when you have removed it and have
  other voices. A first install still gets it.
- If neither your chosen voice nor the included one is installed, the first voice in the voices folder
  speaks.

**1.6.0**

- Roman numerals are read as numbers. "Diablo IV" is "Diablo four" (1.5.0 said "Diablo roman four"), "World
  War II" is "World War two", "Chapter IV" is "chapter four" and "Super Bowl LVIII" is "Super Bowl fifty
  eight". The voice never says "roman" before a numeral any more.
- Rulers and popes get "the" and an ordinal: "Henry VIII" is "Henry the eighth", "Pope Leo XIV" is "Pope Leo
  the fourteenth".
- A single V or X, or VI, after a known title is its number: "Grand Theft Auto V" is "Grand Theft Auto five",
  "Final Fantasy X" is "Final Fantasy ten", "Civilization VI" is "Civilization six".
- The medical IV is spelled: "an IV drip" is "an I V drip".
- Letters that are not numerals stay letters: "Mega Man X", "Malcolm X", "Vitamin D", the word I in "I told
  Charles I was leaving" and in "The Best Book I Read This Year", and a lone VI, which is spelled as before
  ("blind and VI users" is "blind and V I users").
- English voices only. Nothing to set for Roman numerals: they have no box in the settings window. A hidden
  switch turns that rule off (see "Roman numerals" under Speech text tab).
- A repeated symbol is said once: `this is **bold** text` is "this is asterisk bold asterisk text", not
  "asterisk asterisk", and `a == b` is "a equals b". All voices. A new box on the Speech text tab, "Say a
  repeated symbol once (two asterisks as one)", ticked at first, turns it off (Alt+P).

**1.5.0**

- Speech starts sooner. The voice host now uses up to four processor cores for each sentence instead of one,
  and reuses its working memory from one step of a sentence to the next instead of asking Windows for it
  each time. On the developer's 16-core computer the benchmark's ten texts took 2.65 to 2.81 times less time
  than with 1.4.0's settings; a computer with fewer cores gains less (see "Response time" below).
- An interrupted sentence stops at once. When a screen reader cuts speech short (you press a key, or arrow to
  the next line), the voice used to finish synthesizing the sentence nobody would hear, and the next one
  waited behind it; now that work ends within about 15 ms.
- A long first sentence starts after its first clause: the voice speaks the part up to the first comma,
  semicolon, colon or dash followed by a space while it prepares the rest.
- Nothing to set: there is no new control in the settings window.

**1.4.0**

- Three more buttons on the Voice tab: **Test voice** speaks the test sentence with the voice selected in
  the list, whether or not it is the active one, at the speed, volume boost and expressiveness the tab
  shows (Stop stops it); **Refresh** reads the voices folder again, for voices you copied in yourself;
  **Open voices folder** is the old Open folder under its full name.
- **Add voice from zip...**: put a voice's files (`.onnx`, `.onnx.json` and `MODEL_CARD`) in a zip file,
  pick it, and Piper TTS installs the voice. No administrator rights are needed: the voices folder belongs
  to every user of the computer.
- The line below the tabs now names the voice: "Voice ready: Northern English Male." when the window
  opens, "Active voice: ..." when you press Use selected voice. The Volume boost's Reset gave its Alt+T
  shortcut to Test voice (Tab still reaches it).

**1.3.0**

- A "Normalization bias" drop-down on the Speech text tab: Common (the default), Computers, Medical,
  Engineering, Financial or Military. The voice then reads the acronyms, shorthand and units of that field
  the way people in it say them: "SQL" as "sequel" and "16GB" as "sixteen gigabytes" under Computers, "BP"
  as "blood pressure" and "5mg" as "five milligrams" under Medical, "0600" as "zero six hundred" under
  Military, "$1.5M" as "one point five million dollars" under Financial. English voices only; None switches
  it off.

**1.2.0**

- Two more speech text rules, both on at first: "Shorten runs of the same letter to three" turns "wwww" into
  "www" and "aaaaaaaaaaaaaaaa" into "aaa"; "Skip long words" leaves out any word longer than the number of
  characters you set (20 at first; 10 to 100), so keyboard mash such as `laksjdhasd090a980sadasda` is never
  read out. Untick either box on the Speech text tab to hear everything.

**1.1.0**

- Piper TTS Voice Settings follows the Windows app mode: dark when Windows is set to Dark (Settings →
  Personalization → Colors), light otherwise, and it switches when Windows does, even while the window is
  open. A High Contrast theme always wins: the window then uses the system colours, as in 1.0.
- A new speech text rule, "Shorten runs of symbols to three characters" (on at first): `!@$@$!@!@%$` is
  spoken as `!@$` and `Wow!!!!!!!!` as `Wow!!!`, so long strings of punctuation or emoji do not drag on.
  Untick it on the Speech text tab to hear every character.

## Install

You need 64-bit Windows 10 or Windows 11 and about 100 MB of disk space, plus 20 to 140 MB for each voice
you add later (most voices are about 63 MB). Nothing else has to be installed first, and the first voice
needs no internet connection.

1. Download `PiperTTS-Setup-1.7.2.exe`.
2. Run it. When Windows asks whether the app may make changes to your device, answer Yes: the voice is
   installed for everyone who uses the computer.
3. Click Next on each page. On the licence page, choose "I accept the agreement" first. The suggested
   folder, `C:\Program Files\Piper TTS`, is fine. The page "Select Additional Tasks" offers "Make Piper
   TTS my default Windows voice"; it is off unless you tick it.
4. On the last page, leave "Open Piper TTS Voice Settings" ticked and click Finish. In the window that
   opens, press Speak to hear the voice.

The installer includes one voice, the British English "Northern English Male". More voices can be
downloaded from the settings window (see "Get more voices" below). If you remove the included voice and
have other voices, a later install or update leaves it out (since 1.7.0); it comes back only when the
voices folder holds no other voice.

**"Windows protected your PC".** The installer is not code-signed, so Microsoft Defender SmartScreen may
show this message instead of starting it. Click "More info", then "Run anyway". The message comes back
for every new version.

**Smart App Control (Windows 11).** When Smart App Control is on, Windows may block the installer, and
the voice's own programs, without offering "Run anyway". It cannot make an exception for one program:
the only ways around it are to turn Smart App Control off (Windows Security → App & browser control →
Smart App Control settings; read Windows' own warning there first) or to wait for a signed release.

**Running the installer again** repairs or updates Piper TTS and keeps your settings and voices. It never
closes a program that is using the voice (a screen reader, for example); if one is, Setup may ask you to
restart Windows to finish replacing the files.

**Updating to 1.6.0 while a screen reader speaks with Piper TTS.** As with 1.5.0 (next paragraph), Setup may
ask you to restart Windows. The voice host reads the new pronunciation dictionary when it starts, so the word
"roman" is gone from the next thing the screen reader says after Setup: "Diablo IV" is then "Diablo four". The
other Roman numeral rules (rulers, heading words, titles, the medical IV) belong to the part the screen reader
holds, and arrive after the restart; until then "Henry VIII" is "Henry eight".

**Updating to 1.5.0 while a screen reader speaks with Piper TTS.** The screen reader keeps the part of the
voice it loaded until it closes, so Setup asks you to restart Windows. The faster synthesis and the
interrupted sentence that stops at once belong to the voice host, which Setup stops before it copies the
files: they arrive with the next thing the screen reader says, which starts the new host. The early start of
a long first sentence belongs to the part the screen reader holds, and arrives after the restart. If the
screen reader spoke while Setup was still copying, the voice host it started is most likely still 1.4.0's:
it speaks as 1.4.0 did, and Windows replaces it at the restart Setup asks for. You can tell from the host's
log (see Troubleshooting): a 1.5 host writes a line starting with `synthesis threads:` when it starts.

## Use it

Programs list the voice as **Piper TTS**. Which of your Piper voices it speaks with is chosen in Piper TTS
Voice Settings (next section).

**Speech control panel.** Press Windows+R, type `control /name Microsoft.TextToSpeech` and press Enter
(or, in Control Panel: Ease of Access → Speech Recognition → Text to Speech). Choose Piper TTS under
"Voice selection" and press "Preview Voice". The Settings... button beside the voice opens Piper TTS Voice
Settings. Pressing OK while Piper TTS is chosen also makes it the default voice for programs that use the
Windows default.

**NVDA.** Open the NVDA menu (NVDA+N) → Preferences → Settings → Speech. Under Synthesizer press
Change... (NVDA+Ctrl+S opens this directly), choose "Microsoft Speech API version 5" and press OK. Then
choose Piper TTS under Voice. NVDA 2026.1 and later (64-bit) and older versions (32-bit) both work: the
installer puts in both halves of the voice. NVDA's rate and volume settings work; its pitch setting has no
effect.

**Balabolka and other programs.** Choose Piper TTS in the program's voice list (in Balabolka, on the
SAPI 5 tab). Programs built on `System.Speech` or the `SAPI.SpVoice` object find it the same way.

**Narrator** may list Piper TTS among its voices too (Settings → Accessibility → Narrator; on Windows 10,
Settings → Ease of Access → Narrator). This is not guaranteed.

**Response time.** Speech starts when the voice has synthesized its first piece of text. Since 1.5.0 the
voice host uses up to four processor cores for a sentence. It always leaves at least one processor thread
free for the screen reader, unless you set `Threads` yourself (see Troubleshooting). An interrupted sentence
stops at once instead of delaying the next one, and a long first sentence starts speaking after its first
comma, semicolon, colon or dash followed by a space. On the developer's 16-core computer, with one of the
developer's own voices, in two runs, a sentence of 72 characters took 248 and 233 ms to synthesize with
1.4.0's settings and 89 and 80 ms with 1.5.0's. How much faster your computer gets depends on its processor:
one with two cores and no second thread per core uses one synthesis thread, as 1.4.0 did, and should gain
roughly 1.3 to 1.5 times, an estimate from the developer's machine. There is nothing to set. The voice host
uses more memory than in 1.4.0: with a medium voice it rests at about 140 to 195 MB (about 105 to 110 MB in
1.4.0), and while it synthesizes a long piece of text it needs about 300 to 400 MB (about 255 to 315 MB in
1.4.0), about 720 to 830 MB at the slowest Speed (about 570 to 700 MB in 1.4.0).

## Piper TTS Voice Settings

This window chooses the voice, its speed, speaker and volume, and holds the rules that change what the
voice says. Open it from:

- the Start menu: Piper TTS → Piper TTS Voice Settings;
- the Settings... button in the Speech control panel, while Piper TTS is chosen there;
- the installer's last page.

Changes take effect from the next thing a program says; nothing needs restarting. Your settings
belong to your Windows user account; the voices are shared by everyone on the computer. OK saves and
closes, Apply saves, Cancel closes without saving. Ctrl+Tab switches between the two tabs, Voice and
Speech text. The window is dark when Windows is set to Dark (Settings → Personalization → Colors) and
light otherwise; a High Contrast theme always wins.

### Voice tab

- **Installed voices**: your voices, with language, quality, number of speakers and size. "(active)"
  marks the voice Piper TTS speaks with; the line below the tabs names it when the window opens ("Voice
  ready: ...") and when you press Use selected voice.
- **Use selected voice**: makes the selected voice the active one.
- **Get more voices...**: downloads voices from the internet (see below).
- **Add voice files...**: adds a voice you downloaded yourself, for example from
  https://huggingface.co/rhasspy/piper-voices. Choose its `.onnx` file; the matching `.onnx.json` file
  must be in the same folder under the same name plus `.json` (`en_US-amy-medium.onnx` and
  `en_US-amy-medium.onnx.json`). Both are copied into the voices folder, together with the voice's
  `MODEL_CARD` when it is there.
- **Add voice from zip...**: the same, from a zip file that holds the voice's files, in any folder inside
  the zip. Windows unpacks it with its own `tar.exe`; no administrator rights are needed.
- **Remove voice**: deletes the selected voice's files. The active voice cannot be removed; make another
  voice active first.
- **Test voice**: speaks the text from "Text to speak" (below the tabs) with the voice selected in the
  list, even when it is not the active one, at the speed, volume boost and expressiveness the tab shows,
  saved or not. It plays the voice directly, so the Speech text rules are not applied; Speak below the
  tabs tests everything together, through Windows speech. Stop stops it.
- **Refresh**: reads the voices folder again, for voices you copied in or deleted outside this window.
  The line below the tabs then says how many voices are installed.
- **Open voices folder**: opens the voices folder, `C:\ProgramData\Piper TTS\voices`. Every user of the
  computer may add and remove files there.
- **Speaker**: for voices with several speakers (some have more than a hundred), chooses who speaks.
- **Speed**: from 3.0× slower to 3.0× faster in steps of 0.1× (Page Up and Page Down move 0.5×); the
  label beside it shows the result, for example "1.6× faster". A program's own speed setting multiplies
  with this one. Reset returns to Normal.
- **Volume boost**: 0 to 200 %, where 100 % is the voice's normal level. Above 100 % a limiter keeps loud
  passages from distorting; at 0 % (Off) the voice is silent. Reset returns to 100 %.
- **Advanced**: "Use the voice's own expressiveness settings" (ticked at first) keeps the values each
  voice comes with. Untick it to set **Expressiveness (noise scale)**, how much the voice's tone varies,
  and **Timing variation (noise w)**, how much the length of its sounds varies. **Pause between
  sentences** is in milliseconds (200 at first).

### Speech text tab

These rules change what Piper TTS says, never the text a program shows. They are saved in
`%LOCALAPPDATA%\Piper TTS\lexicon.json`.

- **Replacements**: words or phrases to say differently. Add... asks for "Instead of" and "Say", for
  example instead of `NVDA` say `N V D A`. Capital letters do not matter. "Whole word only" (ticked at
  first) matches whole words; untick it to match inside longer words too. Edit... and Remove change the
  selected entry.
- **Replace swear words with**: on at first; words on the list are spoken as "bleep", or as the word you
  type in the box. Edit word list... shows the list, one word per line, with a Restore default list
  button.
- **Web links** (web and e-mail addresses): "Say the site name" (the default; `https://github.com/rhasspy`
  is spoken "link to github dot com"), "Say 'link'", "Skip links" or "Read in full".
- **Normalization bias**: which field's acronyms, shorthand and units the voice reads the way that field says
  them. Common (the default) covers everyday and chat shorthand ("btw" is "by the way", "e.g." is "for
  example", "FYI" is "F Y I"); Computers, Medical, Engineering, Financial and Military each read the same
  letters their own way ("ER" is "emergency room" under Medical; "CO" is "commanding officer" under
  Military; "IR" is "investor relations" under Financial but "I R" under Engineering). Common stays active
  underneath the field you choose. Units after numbers follow the field ("5mg",
  "12mm", "16GB"); Military also reads four-digit times ("0600" is "zero six hundred"), Financial reads
  money with magnitudes ("250K", "$1.5M"). Capital-letter entries match capitals only, so "IT" is spelled
  out while "it" is left alone. Your own replacements are applied first and win. English voices only. None
  switches the bias off. The dictionaries are the files in `C:\Program Files\Piper TTS\bias`; an update
  replaces them.
- **Speak numbers the Piper TTS way** (on at first; English voices only): 0 to 99 as words; three digits
  split in two, so 934 is "nine thirty four" and 105 "one oh five"; four or more digits one by one, so 2026
  is "two zero two six"; decimals digit by digit after "point". Untick it to let the voice read numbers
  its own way. Numbers joined to letters (MP3), times (10:30), ordinals (1st) and dates with slashes are
  always read the voice's own way.
- **Letters of another script** (since 1.7.0; English voices only; on, with no box on the tab): a run of
  letters the voice cannot read is replaced by the script's name, once: "Japanese letters", "Chinese
  letters", "Thai letters", "Cyrillic letters", "Greek letters", "Hebrew letters", "Arabic letters" and so
  on.
  - Spaces, punctuation and digits between letters of the same script do not start a new announcement:
    "グラメス ヴァリス" is one "Japanese letters". Punctuation before and after the run stays.
  - Japanese text with kanji is "Japanese letters"; kanji with no kana beside them are "Chinese letters".
  - One letter alone is "Japanese letter". A single Greek, Cyrillic, Hebrew or Arabic letter keeps its name
    ("π" is "pi", "α + β" is "alpha plus beta"); two or more together are "Greek letters".
  - Korean, Hindi, Bengali, Tamil, Georgian and Armenian are left alone: the voice reads those as words.
  - The Roman numeral characters Ⅰ to Ⅻ, Ⅼ, Ⅽ, Ⅾ, Ⅿ and their small forms are read as their number.
  - A replacement from your Replacements list is applied first, so you can give a foreign word a reading of
    your own.
  - To turn the rule off, close the settings window and put `"foreign_scripts": false` into
    `%LOCALAPPDATA%\Piper TTS\lexicon.json` (create the file with `{ "foreign_scripts": false }` if it is not
    there).
- **Roman numerals** (since 1.6.0; English voices only; on, with no box on the tab): a Roman numeral written in
  capital letters is read as a number.
  - After a heading word such as Chapter, Part, Act, Title, World War or Super Bowl it is the plain number, up
    to 89: "Chapter IV" is "chapter four", "World War II" "World War two", "Super Bowl LVIII" "Super Bowl fifty
    eight". A single I, V or X counts only when the heading word begins with a capital letter: "Volume V" is
    "Volume five", but "volume V" stays a letter.
  - After a ruler's name it is "the" and an ordinal: "Henry VIII" is "Henry the eighth", "Louis XIV's court"
    "Louis the fourteenth's court", "Pope Leo XIV" "Pope Leo the fourteenth", "Hans-Adam II" "Hans-Adam the
    second".
  - A single V or X, or VI, after a title the voice knows is its number: "Grand Theft Auto V" is "Grand Theft
    Auto five", "Final Fantasy X" "Final Fantasy ten", "Civilization VI" "Civilization six".
  - The medical IV is spelled: "an IV drip" is "an I V drip", and so are "IV fluids" and "IV access
    obtained". After a word such as class or type it is a number: "Class IV medications".
  - Other numerals from 2 to 49 are read as their number ("Diablo IV" is "Diablo four", "Final Fantasy VII"
    "Final Fantasy seven"), and the voice never says "roman". The exception is a lone VI, which is spelled
    as in 1.5.0, because it also means "visually impaired": "blind and VI users" is "blind and V I users".
  - A letter that is not clearly a numeral stays a letter: "Mega Man X", "Malcolm X", "Vitamin D", the word
    I in "I told Charles I was leaving" and "The Best Book I Read This Year", and a letter next to another
    single capital letter ("Category I D"). A single C, D, L or M is never a numeral. The word I is looked
    for only after a heading of one word: after two words, or after a royal title and a name, a single I is
    the numeral ("World War I took four years" is "World War one took four years", "Queen Elizabeth I never
    married" is "Queen Elizabeth the first never married").
  - Only the words joined to the numeral by one space count. NVDA puts two spaces between separate things on
    the screen, such as a table's column header and its cell, so "Title" above a cell "I Am Legend" does not
    make the I a number.

  To turn this rule off, add `"roman_numerals": false` to `%LOCALAPPDATA%\Piper TTS\lexicon.json` (with a
  comma between it and the next entry), with the settings window closed. The window has no control for it
  and keeps the value it finds when it saves. If the file is not there yet, create it with only
  `{ "roman_numerals": false }` in it: every other rule keeps its default. To turn the rule on again, change
  `false` to `true` or delete that entry. The change applies from the next thing a program says. Even with
  the rule off, numerals from 2 to 49 (but a lone VI) are read as their number and "roman" is never said,
  because that part is in the voice's pronunciation dictionary.
- **Shorten runs of symbols to three characters** (on at first; all voices): a run of more than three
  characters that are neither letters, digits nor spaces is spoken as its first three, so
  `Wow!!!!!!!! Really????????` becomes "Wow!!! Really???" and a line of `--------` or a row of emoji does
  not drag on. Each emoji counts as one character, however many parts it is made of; runs of three or
  fewer, words and numbers are left alone. Ratings such as ★★★★☆ are shortened too; untick the box to
  hear every character. While it is on, a replacement or swear word written with four or more symbols in
  a row cannot match: write its shortened form instead.
- **Say a repeated symbol once (two asterisks as one)** (since 1.6.0; on at first; all voices; Alt+P; on
  the same row as the box above, to its right): two or more of the same symbol in a row are said once.
  Markdown and code double symbols all the time: `this is **bold** text` is "this is asterisk bold asterisk
  text", `a == b` is "a equals b", `### Title` is "hash Title", `// comment` is "slash comment" and `100%%`
  is "100 percent". Three of the same emoji are one emoji. Three kinds of repeats are kept as written. The
  marks that shape a sentence: full stops, commas, colons, semicolons, question and exclamation marks,
  hyphens and dashes, quotes, and round, square and curly brackets, with their Chinese and Japanese forms
  and the Spanish inverted marks, so `Wait...` and `really??` keep their pause and tone. Rating stars and
  currency signs, where the count is the information: `★★★★☆` and `$$$` stay. And a run of plus signs
  right after a letter, a digit or a closing round or square bracket, so `C++`, `Notepad++` and `arr[i]++`
  keep both plus signs. A sign before a number keeps its place: in `##1` the second hash belongs to the
  number, so both are said. Untick the box to hear every symbol again, for example to hear `2 ** 10` as
  written. While it is on, a replacement or swear word written with two of the same symbol in a row cannot
  match: write it with one.
- **Shorten runs of the same letter to three** (on at first; all voices): "wwww" is spoken as "www",
  "aaaaaaaaaaaaaaaa" as "aaa" and "soooooo" as "sooo". Capital and small letters count as the same letter;
  digits and symbols are left to their own rules, and a word with a digit in it (a hex number such as
  `0xFFFFFFFF`, a product code) is left alone.
- **Skip long words** (on at first; all voices): a word longer than the number in the "longer than" box (20
  characters at first; 10 to 100) is left out, so keyboard mash such as `laksjdhasd090a980sadasda` or a
  pasted hash is never read out. A word is a run of letters and digits with nothing else inside, so
  `state-of-the-art` is four short words. Long real words go too (`antidisestablishmentarianism` has 28
  letters): raise the number or untick the box for languages with long compound words, or add a replacement
  for a word you want to hear, since replacements are applied first. Chinese, Japanese and Thai text, which
  has no spaces between words, is never treated as a long word.

### Below the tabs

- **Text to speak**, **Speak**, **Stop**: speaks the text through Windows speech, as programs will hear
  it. Speak saves the changes on both tabs first. Stop also ends a Test voice from the Voice tab.
- **Use Piper TTS as the default Windows voice**: programs that speak with the Windows default voice use
  Piper TTS. It applies to your Windows user account.

### Get more voices

This needs an internet connection. The window lists the voices of the Piper voice catalogue
(https://huggingface.co/rhasspy/piper-voices) that Piper TTS can speak, about 170 voices in nearly 50
languages. It starts with your Windows language; choose another one, or "All languages", under Language.

- Select a voice to see its details. They include its licence: some voices may be used for
  non-commercial purposes only, so read the licence before using a voice in anything you sell or publish.
- Download saves the voice in `C:\ProgramData\Piper TTS\voices` and checks that it arrived intact.
  Cancel download stops a download. When you close the window, Piper TTS offers to make the new voice the
  active one.
- Quality: Medium and High voices sound best; Low and Very low voices sound thinner. Most voices are
  about 63 MB, High ones up to about 140 MB.
- "(installed)" marks voices you already have. The list is fetched once a day; without a connection the
  last list is shown.

**Medium or high quality?** A high-quality voice needs about five times the processing of a medium one
and about 40–80 MB more memory. On a 16-core Ryzen 9 9950X3D, with the same speaker in both qualities, a
short sentence started speaking after about 0.08 s on medium and 0.4 s on high; the longest sentence
after 0.25 s and 1.3 s. For a screen reader, medium feels more responsive; on a slower PC the gap grows.

Some English voices worth trying (under Language, choose English):

| Voice | Accent | Quality | Size |
|---|---|---|---|
| Northern English Male | British | Medium | 63.2 MB (included) |
| Alan | British | Medium | 63.2 MB |
| Alba | Scottish | Medium | 63.2 MB |
| Cori | British | High | 114.2 MB |
| Lessac | American | Medium | 63.2 MB |
| Amy | American | Medium | 63.2 MB |
| Kristin | American | Medium | 63.5 MB |
| Joe | American | Medium | 63.2 MB |
| Ljspeech | American | High | 114.2 MB |
| Ryan | American | High | 120.8 MB |

## Uninstall

If a screen reader or another program speaks with Piper TTS, switch it to another voice first: a program
left on Piper TTS goes silent once the voice is removed.

Open Settings → Apps → Apps & features (on Windows 11: Installed apps), choose Piper TTS, then Uninstall.
"Uninstall Piper TTS" in the Start menu's Piper TTS folder does the same.

This removes the programs, the voice entry and the included voice. It keeps:

- the voices you downloaded or added, in `C:\ProgramData\Piper TTS\voices`, so that a later install
  finds them again. Delete that folder to remove them.
- your settings and rules (`HKEY_CURRENT_USER\Software\Piper TTS` and the folder
  `%LOCALAPPDATA%\Piper TTS`). Delete them yourself for a completely clean removal.

If a program still had the voice loaded, Windows removes the last files at the next restart.

## Troubleshooting

**Piper TTS is missing from a program's voice list.**

- Close the program and open it again: many programs read the voice list only when they start.
- Windows Settings' own speech page, Microsoft Edge's Read aloud and other programs that list only
  Microsoft's newer voices do not show SAPI 5 voices such as Piper TTS.
- 32-bit programs (NVDA before 2026.1, many games) use the 32-bit half of the voice, which is always
  installed. If such a program still does not list it, run the installer again to repair the
  installation.

**No sound, or the program reports an error.**

- Open Piper TTS Voice Settings. When it opens it checks the active voice: first its files, then it starts
  the voice (the first time takes a second or two). Below the tabs it then says "Voice ready:" and the
  voice's name, or what is wrong: missing voice files, or "The voice could not start:" with the reason.
  Speak runs the same check before it speaks, so a voice that cannot start is reported there instead of
  staying silent. Test voice on the Voice tab reports in the same place.
- Look in the logs folder: paste `%LOCALAPPDATA%\Piper TTS\logs` into File Explorer's address bar.
  `host-<voice>.log` comes from the voice host, the background program that runs the Piper voice (one
  line per request). `sapi.log` comes from the voice inside the program that speaks and is written when
  something fails. For a line on every request in `sapi.log`, set the DWORD value `Debug` to 1 under
  `HKEY_CURRENT_USER\Software\Piper TTS\SAPI`, for example from a command prompt:

  ```
  reg add "HKCU\Software\Piper TTS\SAPI" /v Debug /t REG_DWORD /d 1 /f
  ```

  and set it back to 0 afterwards. Each log is kept under about 1 MB (the previous part is kept as
  `.1`).

**"Another program answered on the voice pipe."** Piper TTS reaches its voice host through a named pipe
that belongs to your Windows account and admits only that account, administrators and the system, and it
talks only to its own `PiperSapiHost.exe`. This message means another program has taken the pipe's name.
Restarting Windows clears it. Each Windows account has its own voice host, and so does NVDA on the sign-in
and secure screens; programs you run as administrator share your account's host, so none of them can keep
the voice from your other programs.

**The first sentence after a break is slow.** The voice host starts when a program first speaks and
closes 10 minutes after the last program that spoke through it has closed, to free memory. The first
sentence after that takes about a second longer while the voice loads.

**Two hidden settings for the response time.** Nothing in Piper TTS writes them and the settings window has
no control for them; they are DWORD values under `HKEY_CURRENT_USER\Software\Piper TTS\SAPI`, set from a
command prompt as `Debug` is above.

- `QuickStart`: 0 stops the early start of a long first sentence, so the voice waits for the whole sentence
  again, as in 1.4.0. Absent or any other number leaves it on. It is read at every utterance, so it applies
  from the next thing a program says.
- `Threads`: how many processor threads the voice host uses for a sentence, 1 to 64; absent, 0 or a number
  above 64 means automatic (the performance cores, at most 4, and never every logical processor). It is read
  only when the voice host starts. A running host stays as long as any program has the voice open (a
  screen reader that speaks with Piper TTS has it open while it runs) and for ten minutes after the last
  one closes, so for a new value close the screen reader and every other program that speaks with Piper
  TTS, wait ten minutes, then start the screen reader again; restarting Windows does the same. The lines
  that `host-<voice>.log` gets when the host starts say how many threads it chose and why ("synthesis
  threads: ...").

  ```
  reg add "HKCU\Software\Piper TTS\SAPI" /v QuickStart /t REG_DWORD /d 0 /f
  reg delete "HKCU\Software\Piper TTS\SAPI" /v QuickStart /f
  ```

**The voice reads numbers digit by digit, says "bleep", says "link to ...", skips repeated punctuation,
says a doubled symbol once or leaves out a long word.** These are the rules on the Speech text tab of
Piper TTS Voice Settings; change or switch them off there.

**A Roman numeral, or a letter that looks like one, is read wrongly.** "Henry the eighth", "chapter four" and
"an I V drip" come from the Roman numeral rule (see Speech text tab), which has no box: it is turned off in
`lexicon.json`, as described there. Some cases are known to go wrong; see Limitations. A replacement on the
Speech text tab fixes a single phrase, since replacements are applied first: for example instead of `John V`
say `John the fifth`.

**The settings window is dark (or light) when you expected the other.** It follows the Windows app mode
(Settings → Personalization → Colors → "Choose your default app mode"), and a High Contrast theme always
wins. To force one look, start it from a command prompt with `--theme light` or `--theme dark`:

```
"C:\Program Files\Piper TTS\bin\PiperVoiceSettings.exe" --theme light
```

**An antivirus program warns about Piper TTS.** The programs are not code-signed, so some antivirus
products may flag the installer or `PiperSapiHost.exe`. If you trust where the installer came from,
restore the file and allow it, and report the false alarm to the antivirus maker.

## Limitations

- Programs see one voice, "Piper TTS". Which Piper voice speaks is chosen in Piper TTS Voice Settings and
  applies to all programs at once.
- No pitch control: Piper cannot change pitch, so pitch settings in programs have no effect.
- In SSML or SAPI XML, only changes of speed (rate) and volume are followed; pitch, emphasis and other
  prosody changes are ignored.
- Programs that highlight the word being spoken get estimated word positions (Piper voices carry no word
  timing), so the highlight can run slightly ahead or behind the voice.
- Voices that need Japanese, Thai, Hebrew, Lithuanian or Chinese phonemizers are not offered: the Piper
  library this version is built on (libpiper 1.8.0, with this project's small patch) cannot speak them.
- Response time was measured on one 16-core computer only; smaller processors were imitated by confining
  the voice to 2 and 4 of its cores. Nothing was measured on a computer without a second thread per core,
  on one with performance and efficiency cores, or with a high-quality voice.
- The number rules work for English voices only, and so does the Roman numeral rule. Other languages' voices
  may still say their own word for "roman" before a numeral.
- Letters of another script: the rule is for English voices only; a long text in such a script says the
  script's name once for each sentence, not once for all of it; digits and punctuation inside a run are not
  spoken ("第3章" is "Chinese letters"); fullwidth Latin letters ("Ｖａｌｉｓ") are not handled.
- Roman numerals that are read wrongly: a generation after a family name ("John Smith III" is "John Smith
  three", not "the third"); a numeral before its noun ("the IV Corps" is "the four Corps"); years
  ("MCMXCIX" is spelled), and any numeral of 90 or more after a heading word ("Psalm CXIX" is spelled); a
  single I after a title ("Final Fantasy I"); "the IV" meaning the fourth part ("the IV stands for four"
  spells it); "Give Henry the IV now" is "Give Henry the fourth now"; a ruler with a single letter the voice
  does not know ("Olav V" is known, "John V" stays a letter); a single-letter ruler at the end of a sentence
  ("Henry V. The king" keeps the letter); "Chapter L" (a single L, C, D or M is never a numeral).
- Letters that are read as numerals: "MK X" (Mortal Kombat) is "MK ten"; V for versus in a headline in
  capitals ("CHARLES V HARRY") is "the fifth"; an initial without its full stop after a ruler's name ("Paul V
  Smith") is "the fifth"; lower-case "vi" (the editor) is "six"; the word I after a capitalized heading word,
  when the verb after it is not one the voice knows ("In this Episode I sing" is "Episode one sing"); the
  medical IV after "through" ("fluids through IV line" is "four line") and in Common's "w/ IV access"
  ("with four access").
- Numerals that keep the letter: "Type I diabetes" and "Category V" (type and category are not heading
  words); a lone VI after a title the voice does not know ("Diablo VI" is spelled); a single I after a
  one-word heading when the word after it usually follows the word I ("Episode I made me cry", "Part I also
  covers" keep the letter, although the number is meant); "Phase I B trials" keeps the letters (a single
  capital letter after the numeral makes it a spelled word).
- Saying a repeated symbol once: repeats with spaces between them stay (`* * *` is three asterisks); the rule
  does not tell code from prose, so `2 ** 10` is "two asterisk ten", and with the box ticked operators and
  Markdown levels sound alike: `a == b` like `a = b`, `##` like `#`, `**kwargs` like `*kwargs` (untick the
  box to hear them whole); a doubled slash is lost in an address the link rule does not shorten
  (`file:///C:/x` is "file:/C:/x") and in a link read in full; and symbols that the screen reader has
  already turned into words before the text reaches the voice (NVDA does that at its higher punctuation
  levels) are words by then, and the rule does not see them.
- 64-bit Windows 10 or 11 only, and the programs are not code-signed (see Install).

## Build from source

This part is for developers.

Requirements: 64-bit Windows 10 or 11; Visual Studio 2026 with "Desktop development with C++" (the MSVC
x64 and x86 tools, a Windows 10/11 SDK and "C++ CMake tools for Windows", which supply CMake and Ninja);
Python 3.10 or later; Git; an internet connection for the first fetch.

Git does not hold the included voice model (63,201,294 bytes): `python build.py fetch` downloads it from
https://huggingface.co/rhasspy/piper-voices (the folder `en/en_GB/northern_english_male/medium/`) into
`voices\`, and `build` and `stage` stop with that hint while it is missing.

From the repository root, in this order (the elevated steps need a command prompt run as administrator):

1. `python build.py fetch`: the pinned inputs (ONNX Runtime 1.22.0, piper1-gpl v1.8.0, doctest, Inno
   Setup 6.7.3 unpacked portably into `tools\innosetup`, the included voice's files), checked against their
   SHA-256.
2. `python build.py libpiper`: first applies `patches\libpiper` to piper1-gpl v1.8.0 (session and run options and a
   call that cancels a running synthesis), then builds libpiper from it and ONNX Runtime 1.22.0 into
   `third_party\libpiper`. It also clones eSpeak NG, so it needs the network. Then it compiles eSpeak NG's
   English dictionary again with `patches\espeak-ng` applied (the dictionary no longer says "roman" before a
   Roman numeral), with the build's own `espeak-ng.exe`: first the unpatched sources, which must give
   upstream's `en_dict` byte for byte, then the patched ones. `--from <dir>` copies an existing libpiper
   install tree instead; it must be a patched build's (one whose `piper.h` has `piper_synthesize_cancel`),
   with the patched dictionary and the record beside it that this step writes. `build` refuses a
   `third_party\libpiper` whose dictionary was not made this way, and `installer` a `dist\stage` whose
   dictionary is not that one (run `stage` again).
3. `python build.py build`: `build\x64` and `build\x86` with Ninja and MSVC.
4. `python build.py test`: first `tools/gen_roman_lists.py --check` (the Roman numeral word lists compiled
   into the engine, `src/common/roman_lists.inc`, must match `data/roman/lists.json`; without `--check` the
   tool writes the file again), then unit tests (x64 and x86), the host test, the libpiper test (the patched
   API on the included voice: thread counts, a cancel from a second thread, reuse after a cancel; and the
   patched dictionary: "Diablo IV" and "World War II" give the phonemes of the same words with digits, "blind
   and VI users" the sounds of "blind and V I users" and not those of "blind and 6 users", and the phonemes of
   "roman" are missing from a phrase full of numerals)
   and the settings window's self-test, in the dark and the light theme.
   `python build.py bench` (not part of `test` or `all`): the synthesis benchmark, written to
   `build\bench\bench-<stamp>.csv`. It has six parts: 1 thread counts, 2 session options one at a time, 3 small
   CPUs (the process confined to 2 and 4 cores), 4 priority under load, 5 the memory arena and its shrinkage, 6
   the configuration that ships against 1.4.0's. Without options it runs parts 1 to 4; `--part N` runs one
   part, `--quick` a short smoke test (the included voice with 1 and 4 threads).
5. `python build.py stage`: `dist\stage` in the install layout.
6. `python build.py register-dev` (elevated): registers `dist\stage` as the Piper TTS voice, for testing
   without the installer. Then `python build.py test --sapi` runs the tests above plus the end-to-end
   SAPI smoke test for x64 and x86 (it speaks aloud on the default audio device).
   `python build.py unregister-dev` (elevated) removes the registration again.
7. `python build.py installer`: two packages, first the source archive `dist\PiperTTS-Source-<version>.zip`
   (the committed files at `HEAD`; skipped outside a git checkout), then `dist\PiperTTS-Setup-<version>.exe`,
   which does not hold the source (from 1.7.2). Release both.
8. `powershell -ExecutionPolicy Bypass -File tools\test_installer.ps1` (elevated): silent install, file and
   registry checks, speech from 64-bit and 32-bit programs, a repair install, uninstall, and a check that
   voices the user added survive it. It removes a dev registration first and puts it back at the end.

`python build.py all` runs libpiper (when missing), build, test, stage and installer in one go.
`register-dev` refuses to run while the installed product owns the voice entry, and `test_installer.ps1`
stops when Piper TTS is installed (pass `-Force` to install over it and remove it). A screen reader that
speaks through Piper TTS keeps the voice's DLL loaded until it exits, whatever voice it is switched to, so
restart it on another voice before the installer test or an install over the product:
`tools\nvda_switch.ps1 -To temp` does that for NVDA without changing its saved settings, and `-To normal`
puts it back. The version number lives in `VERSION`.

Repository layout:

| Folder | Contents |
|---|---|
| `src/common/` | code shared by the engine, the host and the settings window: pipe protocol, settings, sentence splitting, speech text rules, resampling |
| `src/engine/` | `PiperSapi.dll`, the SAPI 5 engine (x64 and x86) and the Settings... button |
| `src/host/` | `PiperSapiHost.exe`, the synthesis host (libpiper and ONNX Runtime behind a named pipe) |
| `src/settings/` | `PiperVoiceSettings.exe`, the settings window and the voice downloader |
| `tests/` | unit tests (doctest), the host test, the libpiper test (`libpiper_test/`), the benchmark (`bench/`), the SAPI smoke test, test data |
| `patches/` | `libpiper/`: the patch `build.py libpiper` applies to piper1-gpl v1.8.0 (session options and the cancel call); `espeak-ng/`: the patch it applies to eSpeak NG's English dictionary sources before it compiles the dictionary (no "roman") |
| `data/` | `bias/`: the Normalization bias dictionaries, installed as they are; `roman/lists.json`: the Roman numeral rule's word lists, compiled into the engine by `tools/gen_roman_lists.py` |
| `installer/` | Inno Setup script, the installer's information page, the icon |
| `tools/` | the installer test, the icon generator, the bias checker, the host log analyser (`analyze_host_log.py`), `gen_roman_lists.py` (writes `src/common/roman_lists.inc` from `data/roman/lists.json`; `--check` compares), `nvda_switch.ps1` (restarts NVDA off Piper TTS for a release, and back); `fetch` unpacks Inno Setup here |
| `LICENSES/` | licence texts installed with the product |
| `vendor/` | single-header libraries: doctest and nlohmann/json (versions and hashes in `vendor/README.md`) |
| `voices/` | the included voice's config and model card (the model itself is downloaded, see above) |
| `docs/` | design spec, implementation plans, research notes |
| `research/` | the SAPI probe used during research |
| `downloads/`, `third_party/`, `build/`, `dist/` | made by the build, not in git |

## Licence and credits

Piper TTS for Windows is free software under the GNU General Public License v3 (`LICENSE`). Its source
code is distributed beside every installer as a separate download, `PiperTTS-Source-<version>.zip`. The
`LICENSES` folder in the install folder holds
the licences of everything it includes; its `README.txt` names the exact versions of the components and
where their sources are.

It is built on:

- **Piper** (libpiper from OHF-Voice/piper1-gpl, v1.8.0, built with this project's small patch in
  `patches/libpiper`), GPL v3: https://github.com/OHF-Voice/piper1-gpl
- **eSpeak NG** (pronunciation; built into libpiper; its English dictionary compiled with this project's
  small patch in `patches/espeak-ng`), GPL v3: https://github.com/espeak-ng/espeak-ng
- **ONNX Runtime** by Microsoft, MIT licence: https://github.com/microsoft/onnxruntime
- **nlohmann/json**, MIT licence: https://github.com/nlohmann/json
- **doctest** (tests only, not installed), MIT licence: https://github.com/doctest/doctest
- **Inno Setup** builds the installer: https://jrsoftware.org/isinfo.php

The voices are trained on datasets by their respective authors; each voice's `MODEL_CARD` names its
dataset and licence. The included "Northern English Male" voice is trained on OpenSLR 83
(http://www.openslr.org/83/), licensed CC BY-SA 4.0.
