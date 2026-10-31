# Financial normalization bias: research notes

Researcher: Claude Sonnet 5.5, 2026-10-31, branch `v1.3-bias`. Deliverable: `data/bias/financial.json`, 344 terms,
16 units, pattern `money_magnitudes`. `python tools/check_bias.py` says: 0 errors, 121 warnings (all explained in
section 8). Format, case rule and exclusions follow `data/bias/README.md`.

## 1. Read this first: findings that reach beyond this file

1. **A lone capital "A" is read as the article "uh".** espeak-ng (so Piper) reads an `A` that is followed by another
   word in the same clause as the weak article, not the letter. Measured (en-gb-x-rp and en-us):
   `A P R` = "uh P R"; `my I R A account` = "my eye ar uh account"; `the M and A deal` = "the M and uh deal"; `Class A
   shares` = "class uh shares". Only a clause-final A is the letter ("I R A." is fine, "I R A account" is not). The
   dictionary source says why: `dictsource/en_list` has `a eI $atend` (the letter reading only at the end of a clause).
   Every other letter is safe, a lone I, O, U and X included.
   - Fix used here: the letter A is written `eh` in a `to` ("eh P R", "I R eh", "triple eh", "class eh"). espeak-ng
     has `eh  eI` in the same file, so it says the letter name /ei/; checked on en-gb-x-rp, en-us, en-gb-x-gbclan,
     en-gb-scotland, en, en-us-nyc and en-029. 60 entries use it. `A-P-R` (hyphens) does not help for a trailing A.
   - The README convention ("C P U", capitals separated by spaces) is right for every letter but A. **The other four
     field files and Common will hit the same bug** (any spelled acronym with an A in it: A P I, A I, A S A P, A T M,
     "A and E", "M and A"). Either each researcher writes `eh`, or the engine maps a standalone `A` in a `to` to `eh`
     (then this file may go back to plain `A`, or keep `eh`, which the engine would leave alone).
2. **Plurals of acronyms need entries of their own** (whole-word rule). espeak-ng says `ETFs` "etf" (the s is lost),
   `IPOs` "eye-po", `REITs` "rate", `IRAs` "eer-uh", `ADRs` "adder", `HELOCs` "hel-ock", `SPACs` "spack". Ten plural
   entries here (etfs, ipos, reits, spacs, nfts, helocs, 401ks, ADRs, IRAs, RSUs). Write the plural with an
   apostrophe: `E T F's` is read "ee tee effs"; `E T Fs` is read "ee tee eff ess".
3. **Roman numerals are read "roman three".** `Basel III` = "Basel roman three", `MiFID II` = "mifid roman two",
   `John Smith III` the same. Entries here: Basel II, III, IV, MiFID II, Tier I, Tier II. A bare `III` cannot be an
   entry (names), so Common or the engine may want a rule.
4. **Years are read digit by digit** by the numbers rule (any 4+ digit group), so "FY 2026", "Q1 2026", "in 2025"
   come out "two zero two six". Financial text is full of years. The Military pattern already reads a year
   "twenty twenty six"; suggest the same for the Financial bias (for example inside `money_magnitudes`, or a
   `years` pattern): a standalone 1900-2099 that is not part of a longer number. Amounts with `$ # pound euro yen` in
   front are left to espeak and come out as a sum ("$1,234" is "dollar one thousand two hundred thirty four"); a
   bare "12,500 shares" is "one two five zero zero shares".
5. **The money pattern meets number+letter shorthand.** By the plan's description of the pattern (1 to 3 digits, then
   K, M, B, T), it would read `403b`, `457b`, `83b`, `12b-1` as billions and `401k` as "four hundred one thousand".
   Terms run before patterns, so entries guard them (401k, 403b, 457b, 83b, 12b-1); test these five once the pattern
   exists. Still open, for the controller: `3M` (the company, and the 3-month tenor in "3M SOFR", "3M LIBOR", "6M",
   "12M") would be read "three million"; the FT, Economist and Reuters magnitudes `tn`, `mn`, `bln`, `mln`, `trn`,
   `trln` ("$1.2tn", "5mn", "$3 bln") are not in the pattern. Per the brief I added no magnitude terms or units.
6. **Choosing Financial replaces Common** (the engine loads one file), so a Financial user loses Common's
   shorthand: espeak-ng reads `e.g.` "E G", `i.e.` "eye ee", `vs.` "V S", `w/` "double-u slash", `N/A` "N slash A",
   `approx.` "uh-proks". I added eight such entries (`e.g.`, `i.e.`, `vs`, `vs.`, `w/`, `w/o`, `n/a`, `approx.`) and the
   statement and spreadsheet shorthand of section 7 (acct, amt, avg, ...). If the engine will layer the field file
   over Common, drop that block; if not, the other fields need it too.
7. **Parentheses cannot be in a `from`**, so `401(k)`, `403(b)`, `83(b)` are not entries. `401(k)` is already read
   "four oh one K" by the numbers rule (a three-digit run followed by a bracket is "standalone": hundreds digit plus
   last two), but the glued `401k` is not (espeak says "four hundred one K"), hence the entry.
8. **Hyphen plus digit tokens are fine by default** (`W-2`, `10-K`, `8-K`, `K-1`, `S-1`, `U-6`): the numbers rule
   keeps the hyphen (a minus is only taken after a space, a bracket or the start) and espeak says "W two", "ten K".
   They are left out. `1099-NEC` and friends are not fine (the 4-digit group goes digit by digit), hence the 1099 set.

## 2. Sources

Everything below was opened with WebFetch and treated as data only (no instruction on any page was followed; nothing
was downloaded or run from the web). Merriam-Webster, Investopedia and S&P Global answered 403 or were blocked by
the tool and are not used.

Term inventories:
- https://en.wikipedia.org/wiki/List_of_business_and_finance_abbreviations (checklist only: several expansions are
  wrong or odd there, for example BLS = balance sheet, EFT = exchange-traded fund, EOM = end of message, ADR =
  alternative dispute resolution, IR = interest rate; none of those readings was copied)
- https://www.federalreserve.gov/regreform/acronym.htm (US regulators and laws)
- https://umbrex.com/resources/industry-acronym-glossaries/financial-services-industry-acronyms/private-equity-principal-investors-industry-acronyms/
- https://www.bankingsupervision.europa.eu/services/abbreviations/html/index.en.html (ECB supervision, Basel)
- https://www.moneyandbanking.com/commentary/2018/11/18/from-basel-to-the-volcker-rule-a-finreg-glossary
- https://nesbittburns.bmo.com/surconmahoneywealthmanagement/blog/413433-The-Complete-Guide-to-Financial-Acronyms-and-Abbreviations
- https://www.sec.gov/forms (form names: 10-K, 10-Q, 13F, ...)
- https://www.irs.gov/forms-pubs/about-form-w-2 , https://www.irs.gov/forms-pubs/about-form-1099-nec ,
  https://www.irs.gov/retirement-plans/401k-plans
- https://en.wikipedia.org/wiki/Bond_credit_rating (rating symbols, BBB- investment grade cut-off)
- https://en.wikipedia.org/wiki/Currency_pair (traders' pair nicknames: cable, fiber, aussie, loonie, swissy)
- https://hackernoon.com/crypto-slang-to-know-dyor-fomo-hodl-and-30-terms (its crude chart slang was ignored)

Pronunciation:
- Wiktionary: https://en.wiktionary.org/wiki/CAGR (/kæɡɚ/, hard g), /wiki/EBITDA (ee-bit-DAH first), /wiki/GAAP (gap),
  /wiki/FICO (FY-co), /wiki/REIT (reet), /wiki/FTSE (footsie), /wiki/Nasdaq (NAZ-dak), /wiki/SaaS (sass),
  /wiki/WACC (wack), /wiki/FIFO and /wiki/LIFO (FY-fo, LY-fo), /wiki/SPAC (spack), /wiki/ESOP (sounds like Aesop);
  no pronunciation given for COGS, CAPM, VIX, LIBOR.
- https://en.wikipedia.org/wiki/Libor (/ˈlaɪbɔːr/ "LY-bor"), https://en.wikipedia.org/wiki/CUSIP (/ˈkjuːsɪp/),
  https://en.wikipedia.org/wiki/Nasdaq (NAZ-dak), https://en.wikipedia.org/wiki/Real_estate_investment_trust
  ("reet"), https://en.wikipedia.org/wiki/Basis_point ("bp", said "bip" or "beep")
- https://www.dictionary.com/browse/heloc ("hee-lok")
- No web source states how SOFR, CECL, NAV, FOMC, ISIN, NIM, MOIC, PCAOB are said (searched, nothing); those readings
  are the conventions heard on CNBC, Bloomberg and earnings calls, marked in section 4.

Machine check (how every `to` was verified): Piper's own phonemizer, `piper.espeakbridge` of the installed
piper-tts 1.4.2 (`C:\Python310\Lib\site-packages\piper`), voices en-gb-x-rp (the shipped voice's espeak voice) and
en-us. The product bundles Piper 1.8; re-run after an upgrade:
```python
import os, piper
from piper import espeakbridge
espeakbridge.initialize(os.path.join(os.path.dirname(piper.__file__), "espeak-ng-data"))
espeakbridge.set_voice("en-gb-x-rp")
for s in ("the A P R is high", "the eh P R is high", "ETFs", "E T F's", "Basel III"):
    print(s, [p[0] for p in espeakbridge.get_phonemes(s)])
```
Also read: `docs/superpowers/plans/2026-10-31-normalization-bias.md` (terms, then units, then patterns; longest `from`
first; the money pattern's magnitudes) and `src/common/text_rules.cpp` (numbers rule, default swear list; none of the
`to` words is on that list; `spack` and `cack` are the usual readings of SPAC and CAC and are slang elsewhere, so a
user who adds them to the censor list will bleep SPAC and CAC).

## 3. Reading conventions used

- **Spell** when the field spells it: `E P S`, `C F O`, `N Y S E` (139 readings are pure letters; the letter A is
  `eh`, see 1.1; plural `E T F's`).
- **Word** when the field says a word: a respelling espeak-ng was checked on, hyphens between syllables (34):
  `ee-bit-dah`, `fy-co`, `hee-lock`, `so-fer`, `lie-bor`, `nazz-dack`, `footsie`, `cue-sip`, `fy-fo`, `faz-bee`.
  Plain words where the spelling already works: `reet`, `sass`, `wack`, `gap`, `cogs`, `pin`, `spack`, `cack`,
  `tether`, `ether`, `bitcoin`, `fannie mae`. Rejected respellings (measured): `cager` (soft g, "kay-jer"), `sy-fy`
  (SIFI, "sih-fy"), `yoo-ri-bor` (EURIBOR, "rye"), `mif-id` (MiFID, "eye-dee"), `pass` (PaaS, "pahss" in en-GB).
- **Expand** when the field says the long form or the letters would be ambiguous to a listener: YoY, YTD, bps, P/E,
  IR, TAM, SAM, SOM, DJIA, VaR, PoW, PoS, the rating scale ("triple eh", "double B plus", "triple B minus").
- **Case rule:** 177 exact-case entries (a `from` with a capital: institutions, macro releases, two-letter codes,
  anything whose lowercase is a word or a name: Roi, Ira, roe, cob, mom, wow, sec, apr) and 167 any-case entries (an
  all-lowercase `from`: analyst and chat shorthand that is also written lowercase or in mixed case: CapEx, SaaS, DeFi,
  Nasdaq, MiFID, dApp, BoE, EBITDA). No entry pair differs only in case, except AAA/Aaa and POS/PoS, which are
  different exact-case strings on purpose (Moody's; point of sale / proof of stake). Limit of the rule: a headline in
  all capitals ("SAM ALTMAN", "BEA SMITH") still fires the exact-case entries SAM, BEA, IRA, ROI, PIN, EIN.
- **Terms and units both:** `bps` (standalone "bps" is a term, "25bps" glued is the unit), `yr`, `yrs`. The unit rule
  only fires on a number, so units cannot cause the BP plc problem: `bp` is a unit only ("10 bp", "10bp"); as a term it
  would turn "BP plc" into "basis point plc".
- **Units (16):** bp, bps, pp, ppt, ppts, pts (basis points, percentage points, points), x and X (multiples: "3.5x"
  = "3.5 times", "1x" = "1 times", which is how leverage is said), y and Y (rates tenors: "10Y" = "10 year", both
  forms "year" because it is said "ten year yield"), yr, yrs, mo, mos, wk, wks. `pp` is also pages ("pp. 12"), which a
  number never precedes, so only "5 pp" is misread. The single-letter keys x, X, y, Y are unusual for units: delete
  them if the reviewer prefers (the first two are the ones that matter).

## 4. Ambiguous terms and how they were resolved

| Term | Competing readings | Resolution |
| --- | --- | --- |
| PE | private equity; the PE ratio; both said "P E" | `P E` (the brief suggested "private equity", which would turn "PE ratio" into "private equity ratio") |
| AP, AR, GL | accounts payable / receivable / general ledger; AP also the Associated Press dateline "(AP)", AR Arkansas | spelled `A P`, `A R`, `G L`; `a/p`, `a/r` are unambiguous and expanded; `a/c` is "account" |
| IR | investor relations; interest rate; infrared | "investor relations", as the README's own example; rates desks say "I R" |
| LTV | loan to value; customer lifetime value | `L T V` (both are said that way, so no choice needed) |
| PMI | private mortgage insurance; purchasing managers index | `P M I` |
| CFO | chief financial officer; cash flow from operations | `C F O` (OCF is the cash-flow one) |
| CMO | chief marketing officer; collateralized mortgage obligation | not an entry (read right as letters) |
| CY | calendar year; current year | "calendar year" (sell-side); noted |
| ATM | cash machine; at the money | `A T M` |
| EM, EV, FX, IG, HY | all said as letters in the field | spelled (IG and HY could be expanded; kept as said) |
| NAV | "N-A-V" and "nav" are both heard | `N A V` |
| ETH | "eth", "ether", "E T H"; ETH Zurich | "ether", exact case |
| DJIA | "the Dow" / "D J I A" | "dow jones industrial average" |
| IFRS | "I-F-R-S" / "eye-furs" | `I F R S` |
| PCAOB | "P-C-A-O-B" / "peek-a-boo" | spelled |
| CECL | "C-E-C-L" / "sessle" / "seckle" | spelled |
| TAM, SAM, SOM | said as words ("tam", "sam", "som") or expanded; SAM is "serviceable addressable" or "serviceable available" | expanded; SAM = "serviceable addressable market" |
| BoE, BOE | Bank of England; barrels of oil equivalent | `B O E` for both |
| COA | chart of accounts; certificate of analysis | `C O eh` (spelled) |
| CAC | customer acquisition cost; CAC 40 | "cack" |
| Q1 to Q4 | quarter; question number in a Q&A list | quarter, exact case |
| Co. | company; Colorado ("Denver, CO.") | exact case `Co.`, so "CO." stays |
| A/C | account (UK, India); air conditioning | "account" |
| SMA, EMA | moving averages; separately managed account; European Medicines Agency | spelled |
| OCC | Comptroller of the Currency; Options Clearing Corporation | `O C C` |
| AA, BB, A-, B- | rating scale; AA batteries, BB gun | the rating reading (financial bias) |
| CAD | Canadian dollar; computer-aided design | `C eh D` |
| ARM | adjustable rate mortgage; Arm Holdings; the word arm | **excluded**, see 5 |
| bp | basis point; blood pressure; BP plc | unit only (section 3) |

In this table spelled readings are written with a plain `A`; in the file the letter A is `eh` (section 1.1).

## 5. Where this file differs from the brief

- `CAGR` is "cagger" (short a, hard g: Wiktionary /kæɡɚ/ and espeak's own default), not "cager" ("kay-jer").
- `AR`, `AP`, `GL`, `PE` are spelled, not expanded (section 4).
- `ARM` is not an entry. The mortgage world says "arm" as a word, which is what the voice already does; an expansion
  would turn the Arm Holdings ticker ARM and "ARM chips" in every semiconductor story into "adjustable rate mortgage".
  To add it anyway: `{ "from": "ARM", "to": "adjustable rate mortgage" }` (exact case).
- `bp` is a unit only; `bps` is a term and a unit (section 3).
- `401(k)` cannot be an entry (parentheses); `401k` is.
- `IFRS` is "I F R S", `NAV` "N A V", `ETH` "ether" (the brief offered both ways).
- `Q1` to `Q4` exact case, as asked; `H1`, `H2`, `1H`, `2H`, `1Q` to `4Q` added.
- `NASDAQ`, `FTSE`, `LIBOR`, `SOFR`, `HELOC`, `FICO`, `CUSIP`, `ISIN`, `REIT`, `SPAC`, `CAC`, `WACC`, `GAAP`, `COGS`,
  `SaaS`, `DeFi`, `EBITDA` follow the brief's readings.
- Added beyond the brief: the rating scale, plurals, Class A / Series A, Basel and MiFID numerals, 1099 forms,
  tax and retirement shorthand, FX pair names, the statement shorthand block.

## 6. Excluded on purpose

- **Ordinary words in that casing:** bid, ask, offer, call, put, long, short, bull, bear, hawk, dove, par, cap, gap,
  float, yield, coupon, margin, spread, swap, hedge, option, future, bond, note, bill, stock, share, fund, trust,
  equity, debt, asset, lot, tick, pip, pit, alpha, beta, delta, gamma, theta, fed.
- **Single letters:** none. K, M, B, T as magnitudes are the code pattern's job; `x`, `y` exist only as unit keys.
- **Magnitudes and currency signs** (K, M, MM, B, bn, T, $, euro, pound, yen): `money_magnitudes`.
- **Names:** tickers (AAPL, MSFT, SPY, QQQ ...), people, companies. "Roi", "Ira", "Apr", "cob", "roe", "mom", "wow",
  "sec" are protected by exact case.
- **Profanity or crude:** the crypto slang page lists crude chart slang (not copied); `BS` (balance sheet / the
  vulgar abbreviation) is not used and neither is `B/S`. `POS` stays (point of sale; said as letters either way).
- **Ambiguous, so no entry:** `AMT` (amount on statements, alternative minimum tax), `SAR` (Saudi riyal /
  suspicious activity report), `TRY` and `RUB` (currency codes that are words), `VAT` ("vat" and "V A T" are both
  heard).
- **Read right by default, checked:** `CD`, `CEO`, `CIO`, `GP`, `LP`, `PIK` ("pick"), `SOX` ("socks"), `TARP`, `ERISA`,
  `FINRA`, `FinCEN`, and the currency codes `USD`, `GBP`, `JPY`, `CHF`, `CNY`, `CNH`, `HKD`, `SGD`, `KRW`, `MXN`, `BRL`,
  `NZD`, `DKK`, `RMB`. Only EUR, AUD, CAD, INR, ZAR, SEK, NOK are entries ("yor", "awed", "cad", "inner", "zar",
  "sek", "nok" by default).
- **Not expressible in a `from`:** `401(k)`, `403(b)`, `83(b)` (parentheses), the euro sign in €STR, the Unicode
  minus of "BBB-" as Wikipedia writes it, and glued tokens such as `FY25` and `4Q25` (the whole-word rule never
  splits letters from digits; espeak reads "F Y twenty five" itself). `Q1'25` and `H1-26` are split at the apostrophe
  or hyphen and come out as "first quarter" plus the number.
- **Tenors** like `3M SOFR`: see 1.5.

## 7. Entries by group (344)

| Group | Terms |
| --- | --- |
| Reporting periods and comparisons | 42 |
| Income statement, cash flow, balance sheet, accounting | 42 |
| Returns, valuation, ratios | 22 |
| Deals, private equity, venture, equity compensation | 25 |
| Exchanges, indexes, benchmarks | 11 |
| Trading, orders, technical analysis | 18 |
| Credit, fixed income, bank capital, ratings | 38 |
| Central banks, regulators, macro, currencies | 40 |
| Banking and personal finance, tax forms | 37 |
| Accounting roles and business reporting | 32 |
| Crypto | 14 |
| Shorthand of statements, spreadsheets and business writing | 23 |
| **Total** | **344** |

Units: 16. Entries with a note: 50. Entries with `eh`: 60. Pattern: `money_magnitudes`.

Left out because the voice already reads them right (checked, 133; re-add if a future voice or engine disagrees):
13d, 13f, 13g, 20-f, 6-k, 8-k, AGM, B+, BLS, BSA, CBO, CDO, CDS, CFP, CIO, CMO, DAO, DAX, DCA, DEX, DMA, DPO, DPS, DSO,
DTA, DTL, FCA, FHA, FRN, FTE, GMV, GSE, GTC, GTM, HFT, HUD, JOLTS, MBO, NDA, NPA, NPL, NRR, NSF, NWC, PEG, QT, RBA, RBI,
RSI, RSU, SIPP, SLR, SMB, SPV, TIPS, arpu, bdc, bnb, cbdc, cboe, cbot, ccar, cet1, cfpb, cftc, cmbs, cme, cvv, dfast,
dscr, dtcc, dxy, fcfe, fcff, ffo, fhfa, fhlb, frb, fsoc, gnp, hmrc, hqla, hra, irs, k-1, lcr, lgd, lme, lse, mbs, mlp,
nbbo, ndx, nfp, nirp, nsfr, nymex, oecd, pbgc, pce, pp&e, rbnz, rmbs, rmd, rrp, rrsp, s-1, s-3, s-4, snb, spx, ssn,
stoxx, t+1, t+2, tfsa, tlac, tsr, tsx, tvl, tvpi, u-3, u-6, vix, vwap, w-2, w-4, w-9, wti, wto, xbrl, xrp, zirp.

Left out as too rare for the budget (35): 10-k, 10-q (both read right, see 1.8), 1099-r, ATS, CVaR, DIO, DV01, ECN, LEI,
OIS, ROTE, accts, approx (the `approx.` form is in), eoq, ev/ebit, ev/revenue, fincen, finra, hkex, icfr, iorb, nber,
ncua, p/cf, piti, qtrs, r&d (reads right), sec 1031, sedol, sifi, sotp, twap, xirr, ycc, ytc.

## 8. Checker warnings, all reviewed

- **Two-letter `from` (19):** AA, BB (ratings), AP, AR, GL, CY, EM, EV, FX, FY, HY, IG, IR, LY, PE, PY, QE, VC, YE. All
  are exact-case capitals; each is an accounting, rating or finance code that the voice reads wrong by default (AP
  "ap", AR "ar", CY "sigh", PY "pie", LY "lie", YE "yee", QE "kee", IR "er", HY "high", IG "ig", PE "pee", EV "ev",
  EM "em", AA "ah"; BB is "bee bee"), except FX, GL, VC, which are redundant but on the brief's list. Their other
  meanings are in section 4.
- **All-lowercase `from`, 102 entries, none an English word or a given name:** aml amt apy avg boc boe boj bps btc chg
  div ebt eod eom eoy eps esg etf fcf fye ico inc ipo kpi kyc lfl ltm mkt mtd nft ntm ocf oci okr pct pmt qoq qtd qtr
  qty ttm vs yoy yr yrs ytd ytm ytw acct affo amex aoci bnpl cagr capex capm comex corp cusip dapp dapps defi divs dyor
  ebit ebita ebitda ebitdar etfs fica fico fifo fytd gaap heloc helocs ipos isin itin libor lifo macd mgmt mifid moic
  nasdaq nfts nopat opex pboc reit reits roce roic rotce saas sofr spac spacs usdc usdt wacc. They are lowercase on
  purpose: these are written "ytd", "etf", "ipo" in chat and notes and "CapEx", "SaaS", "Nasdaq", "Amex", "BoE",
  "Heloc" in mixed case, and one entry then covers every casing. Look twice at `div` (HTML tag elsewhere, "dividend"
  here), `inc` and `corp` (company suffixes: "Inc." is read "ink" by espeak), `boe` and `boc` (letters either way),
  `ico` and `itin` (rare surnames at most).
- Entries whose `from` ends in a dot (`p.a.`, `e.g.`, `i.e.`, `vs.`, `approx.`, `Co.`) consume the dot; `inc` and `corp`
  leave it ("Apple incorporated." does not break the clause in espeak, checked).
- The checker does not test case-insensitive near duplicates; there is none that matters (section 3).

## 9. Counts

- Terms: **344** (README range 200 to 400, brief 200 to 350, minimum 150). Exact-case 177, any-case 167.
- Units: **16** (brief 5 to 20).
- Letters-only readings 139, hyphenated respellings 34, `eh` entries 60, plurals 10, notes 50.
- Verified: valid JSON, UTF-8 without BOM, LF, two-space indent, sorted by `from`, one entry per line; `check_bias.py`
  exit 0. A throw-away emulation of the engine rules (terms, units, a simple money pattern; the real `bias.cpp` does
  not exist yet) was run on 28 sample finance sentences (earnings lines, rates, retirement, tax, credit, crypto, FX)
  and the output phonemized; the readings in this file are the ones it showed. Nothing else in the repo was touched.
