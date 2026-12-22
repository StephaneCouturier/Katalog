---
id: SpecLanguages
title: Languages — interface language selection
description: Requirements for how Katalog chooses the interface language on a new install, how a stored language is honoured, and why no behaviour may depend on the position of a language in the supported list.
version: "3.1"
---

# LANGUAGES — INTERFACE LANGUAGE SELECTION

![Status](https://img.shields.io/badge/Status-Approved-brightgreen) ![Version](https://img.shields.io/badge/Version-3.1-blue) ![Implementation](https://img.shields.io/badge/Implementation-mostly%20complete-green) ![Verification](https://img.shields.io/badge/Retest-pending-orange)

## Context

Katalog ships one translation per supported language and picks one of them at
startup. This page owns **which language the application selects and stores** —
first run, a stored value, and what the Settings control displays. It does not
own how translations are produced: the `.ts` / `.qm` pipeline, the K2 `MainWindow`
context versus the per-QML-file contexts of K3, and the byte-exact K2→K3 string
bridge are the translation agent's subject (`.claude/agents/translations.md`).
Pages that cite this spec for the byte-exact bridge are citing that agent file's
subject, not a requirement below.

The page exists because of a defect reported on the app defaulting to the first language in the list.
Two independent paths can produce a position-0 language, and both were measured
rather than assumed:

- **Resolution reads the wrong locale.** System-language detection used the
  *format / region* locale. On macOS the Preferred-Languages list and the Region
  are independent settings, so a user reading the interface in English while
  formatting dates for another region resolves to that other region's language —
  or, when it is unsupported, falls through. `LNG-F4` closes this.
- **The Settings control falls back to its own default index.** A language
  control populated from the list and then asked to select a stored code that is
  not in the list keeps its default index — index 0, Bulgarian. One click or one
  press of Enter then stores Bulgarian permanently. This happens in **both**
  versions: in K3 the restore loop only assigns when a code matches, and in K2
  `setCurrentText` on a non-editable combo silently does nothing for a value it
  cannot find. `LNG-F5`, `LNG-C1` and `LNG-C2` close this.

> **K2 is in scope here.** The maintainer decided on 2026-09-21 that both
> versions are to be hardened ("we need to robustify both K2 and K3"), despite K2
> being in maintenance mode. `LNG-F4` reaches K2 automatically because detection
> lives in shared core (`LNG-C3`); `LNG-F5` and `LNG-C2` are separate repairs in
> each version's Settings control. The two versions do **not** share one settings
> file while K3 is a pre-release (`LNG-C5`), so neither repair covers the other.

> **Diagnostics were deliberately not requested.** The maintainer chose to harden
> every path that can produce a position-0 language rather than ask the tester
> which one bit. The consequence is recorded honestly: **it is not known which
> path produced this report.** The macOS mechanism behind `LNG-F4` is *inferred*,
> because the UI-language-versus-region split cannot be reproduced on Linux,
> where both derive from the same environment variables. What is measured is the
> improvement, not the cause — see *Measured evidence* below.

> **Reading the requirement IDs.** Each requirement has a permanent ID. IDs are
> never renumbered or reused; a retired requirement is marked `[Removed]`, not
> deleted. Status is one of `[Implemented] / [Planned] / [Backlog] / [Removed]`.

> **On the statuses below.** Most rows are `[Implemented]`. The exceptions are
> `LNG-F6`, `LNG-F7`, `LNG-C4`, `LNG-C7` and `LNG-C13`, which are `[Planned]`, and
> `LNG-C15`, which is `[Backlog]`. In this project `[Implemented]` means **built,
> not retested**: the status vocabulary has no separate *verified* value. The
> three repairs of `LNG-F4`, `LNG-F5` and `LNG-C2` were applied on 2026-09-21
> and both versions compile and link; the resolution of `LNG-F4` was measured by
> compiling the real `core/language.cpp` into a harness (see *Measured evidence*).
> What has **not** happened is that nobody has yet opened either version's
> Settings page and looked at the language control, and the macOS report itself
> was never confirmed — diagnostics were deliberately not requested. The charter
> at the foot of this page is the instrument for that, and the *Retest* shield
> above stays orange until it has been walked through.

---

## Scope at a glance

**In scope:** resolving the interface language on a new install, migrating and
sanitising a stored language code, what is allowed to write the stored language,
what the Settings language control displays, and the ban on depending on the
order of the supported-language list. K2 and K3 equally. Since issue #834 also:
the key-term glossary (one approved word per key term and language), the
product name staying untranslated, and the report-only check script that
verifies translations against the glossary and for character errors.

**Out of scope (non-goals):** the rest of the translation pipeline, `.ts` / `.qm`
files, the K2→K3 context bridge and AI batch-fill (`.claude/agents/translations.md`); adding
or removing a supported language; the documentation site's own languages; live
retranslation versus restart, which is an existing difference between the two
versions and is not changed here.

---

## Operational requirements — *why / for whom*

Goals in real use, independent of how they are built.

| ID | Requirement | Status |
|----|-------------|--------|
| LNG-O1 | A new install starts in **the language the user reads their operating system in**, when Katalog supports it, and in English otherwise. *This intent was ratified by the maintainer on 2026-09-21*, in preference to the narrower reading "Katalog follows the system region". It is the reading that makes `LNG-F4` a repair of an unmet goal rather than a change of behaviour — so if the intent is ever disowned, `LNG-F4` must be re-judged as a new requirement, not quietly kept. Before `LNG-F4` the goal held only where the operating system's region and reading language happened to agree. | [Implemented] |
| LNG-O2 | After first run the interface language is only ever the one the user chose. Katalog MUST NOT change it on the user's behalf, and MUST NOT store a language the user never selected. | [Implemented] |

## Functional requirements — *what the system does*

Observable behaviour that can be triggered and watched.

| ID | Requirement | Status |
|----|-------------|--------|
| LNG-F1 | On first run — no interface language stored — Katalog resolves the system language, uses it, and stores it. A resolved language that Katalog does not support becomes English (US). | [Implemented] |
| LNG-F2 | A stored legacy Czech code `cz_CZ` is migrated to the standard `cs_CZ` and rewritten. | [Implemented] |
| LNG-F3 | A stored language code that Katalog does not support is replaced by English (US) and rewritten, so that what is stored is always a language the application can actually load. | [Implemented] |
| LNG-F4 | System-language resolution reads the operating system's **reading-language list** (its UI languages), not its format/region locale. Each tag is normalised to Katalog's code form (`en-US` → `en_US`). The list is walked **in the user's order of preference**, one tag at a time: for each tag, first an exact match against a supported code, then a match on the language part alone, resolving to that language's supported variant (`en` → `en_US`, `pt` → `pt_PT`); only if that tag gives nothing does resolution move to the next tag. After the whole list: the system format locale, as before; then English (US). **A language lower in the list never wins over a higher one that Katalog supports.** **This is the fix for the reported defect's detection path** — see Context. It reaches K2 and K3 together through shared core (`LNG-C3`). *Amended by #831 on 2026-12-19:* the earlier rule ran the exact-match pass over the whole list before the language-only pass, so a lower-ranked exact match beat the user's first language (reading list `en_CA` then French started in French). | [Implemented] |
| LNG-F5 | The Settings language control shows the language actually in effect as its selection. When that code is absent from the supported list it shows **English (US)** — which is what `LNG-F3` has already stored, so the control reports the truth rather than substituting a guess. It MUST NOT be left on whatever entry happens to be first. Were English (US) itself ever absent from the supported list, the control shows **no selection** — still never the first entry. Applies to the K2 combo box and the K3 combo box alike. | [Implemented] |
| LNG-F7 | A stored legacy Slovenian code `si_SI` is migrated to the standard `sl_SI` and rewritten, at K2 and K3 start-up alongside the `LNG-F2` Czech migration. (`si` is Sinhala in ISO 639-1; Slovenian is `sl`.) | [Planned] |
| LNG-F6 | Error texts raised in core and shown to the user (status bar, error dialogs, import results) are translatable. They are wrapped as `QCoreApplication::translate("MainWindow", ...)`, the existing core precedent, and their English text stays unchanged. The covered texts are listed in `LNG-C7`. (Issue #833 point 6.) | [Planned] |
| LNG-F8 | Katalog has a list of **key terms** — words that name its own concepts, such as Device, Catalog, Collection and Storage. Each key term has **exactly one approved translation in each language**. Whenever an English source text contains a key term, its translation in every language uses that approved word; grammatical forms of it (plural, case endings and so on) are allowed, a different word is not. Which words are key terms is decided in the glossary files, not in this spec. (Issue #834.) | [Implemented] |
| LNG-F9 | The product name **"Katalog" is never translated**: it appears exactly as "Katalog" in every language, inside any translated text. (Issue #834.) | [Implemented] |
| LNG-F10 | A check script reports every finished translation whose English source contains a key term but whose translated text contains none of the accepted forms of that term's approved word, and every finished translation that contains one of the words the glossary lists as rejected for that term. Entries marked unfinished, vanished or obsolete are not examined. The report names the language, the source text and the term involved. (Issue #834.) For the rejected-word check the English source is matched more widely (2026-12-22): any word form starting with the term (*tagged*, *Searching*), *Back up* for Backup, and camelCase parts (*NewCatalog*); a term joined to another lowercase word (*folderpath*) is still not matched. The approved-word check keeps the strict match, since a verb form may be translated without the noun. Each glossary decision that replaced a word lists the old word as rejected, unless it is part of other legitimate wording. | [Implemented] |
| LNG-F11 | The same check script reports character errors in finished translations (entries marked unfinished, vanished or obsolete are not examined): letters from an alphabet the language does not use (for example Cyrillic letters in Latin-script Serbian), accented letters stored as a base letter plus a separate accent mark instead of the single combined character (Unicode NFC form), and translations whose placeholders (`%1`, `%2`…) or markup tags differ from those of the English source. (Issue #834.) | [Implemented] |
| LNG-F12 | The same check script reports any glossary file that is not valid UTF-8 text, naming the file. (Issue #834.) | [Implemented] |
| LNG-F13 | **No shared word.** Within one language, two different key terms never have the same approved word. The check script reports every language glossary file in which two terms share an approved word, naming the language, the word and both terms. There are no exceptions in the check. If a language genuinely has only one word for two terms, that is a maintainer decision, and the note of both terms' rows in that language's glossary file records it. (Since 2026-12-19 no language has a shared word: Tag and Label, which shared one in 12 languages, now have distinct words in all of them.) (Issue #834.) | [Implemented] |

## Constructional requirements — *how it is built / limits / MUST-NOTs*

Boundaries and implementation constraints, not user-visible behaviour.

| ID | Requirement | Status |
|----|-------------|--------|
| LNG-C1 | **No behaviour may depend on the order of the supported-language list, and no control may use list position 0 as an implicit fallback.** A language is always resolved by code lookup. The order is arbitrary: it is roughly alphabetical by code but not consistently so (Greek sits after French), and the entry that happens to be first — Bulgarian — is what the reporter saw as "Russian". Reordering the list, or inserting a language ahead of the first, MUST NOT be able to change which language a user gets. **One consequence to watch when a language is added:** `LNG-F4`'s match on the language part alone is unambiguous only because each supported language appears exactly once in the list. Adding a second variant of a language already present — a `pt_BR` beside `pt_PT` — would make that match resolve to whichever of the two comes first in the list, which is precisely the order dependence this row forbids. Adding such a variant therefore requires the tie to be decided explicitly, not left to the list. | [Implemented] |
| LNG-C2 | The stored interface language is written **only** as the result of an explicit user choice, or by the first-run, migration and sanitise rules of `LNG-F1`–`LNG-F3` and `LNG-F7`. **Constructing or populating a control MUST NOT write it.** In K2 the language combo's change signal is connected by the generated UI and writes the setting, so adding the first item moves the index from −1 to 0 and stores Bulgarian before the stored value is restored: the population must not emit. This is the mechanism by which a user who never opened the language control can still end up with one stored. | [Implemented] |
| LNG-C3 | System-language resolution lives in **one** place in shared core (`core/language.cpp`, `Language::getSystemLanguage()`) and is called by both K2 (`qt_widgets/main.cpp`, `qt_widgets/mainwindow_setup.cpp`) and K3 (`qt_quick/main.cpp`). A change to its body changes both versions. K2 being in maintenance mode does not exempt it, and a change here MUST be stated as affecting K2 as well. The repair of `LNG-F4` changes this method's body only — no new core method, no header change. | [Implemented] |
| LNG-C4 | Supported-language codes are standard locale names (`cs_CZ`, never `cz_CZ`; `sl_SI`, never `si_SI`). `LNG-F2` and `LNG-F7` exist because earlier non-standard codes were once stored. | [Planned] |
| LNG-C5 | The interface language is stored in the **single application settings file**, not per collection: one file for the whole installation, chosen once at startup between the portable location next to the executable and the user's configuration directory. Opening a different collection does not change which file it is, and does not re-run `LNG-F1`–`LNG-F3` or `LNG-F7`. While K3 is a pre-release it uses its own file name, so K2 and K3 currently store their language **separately** — which is why hardening one version does not harden the other, and why `LNG-F5` and `LNG-C2` are required in both. | [Implemented] |
| LNG-C6 | These repairs introduce **no** new user-visible string, and change and remove none. Nothing in the translation files is touched. | [Implemented] |
| LNG-C7 | The `LNG-F6` change is bounded to **exactly 20 new translation slots plus 1 reuse**, with **no new method and no signature change**. *Import (9):* "Path does not exist: %1", "Source catalog id %1 not found", "Source device id %1 not found", "Failed to begin transaction", "Failed to commit transaction", "No CollectionImport link found for target device", "Failed to begin transaction for update", "Failed to commit update transaction", "No previously imported devices found from this source". *Reuse (1):* "No source collection is open" becomes "No source collection is open." (one-character English change, approved by the maintainer) so that it reuses the existing translated text. *Catalog (7):* "No device or catalog configured", "Catalog operation failed: %1", "Failed to query files for MIME verification", "Failed to query files for metadata extraction", "Failed to prepare temporary table", "Invalid catalog configuration", "Catalog operation failed with exception". *Device update (4):* "Invalid storage device", "Invalid root device provided", "Operation already running", "Operation failed: %1". *Deliberately left out:* "Import cancelled" (unreachable — `requestStop` is never called); "Schema version mismatch: source=%1, target=%2" (embedded in an already translated sentence); database driver texts (they come from the database library). Any string beyond this list needs a new decision. `LNG-C6` still holds for the language-resolution repairs it covers. | [Planned] |
| LNG-C8 | Only the maintainer may change the approved translation of a key term. Whoever changes one must, in the same change, update every existing translation that uses the old word, so that no language is ever left with two words for the same key term. (Issue #834.) | [Implemented] |
| LNG-C9 | A wording proposed by a contributor or a bug reporter is **never adopted just because it was proposed**. It is first checked against the glossary: if it conflicts with an approved key-term translation it is rejected, unless the maintainer decides to change the approved word itself (which then follows the rule that every translation using it is updated in the same change). (Issue #834.) | [Implemented] |
| LNG-C10 | The glossary lives in the folder `translations/glossary/` as plain CSV files in UTF-8. `terms.csv` is the master list, in English: one row per key term, giving the term, what it means in Katalog, and where in the application it appears. Each language has its own file named by its language code (for example `de_DE.csv`), with the columns `term` (must match a term in `terms.csv`), `approved` (the one approved word), `stems` (the accepted beginnings of its grammatical forms), `forbidden` (synonyms that must not be used) and `note`. When a cell holds several values they are separated by `\|`. This format was chosen so that contributors can read and edit a language's glossary on GitHub (shown as a table, editable in the browser) or in any spreadsheet, one file per language. (Issue #834.) | [Implemented] |
| LNG-C11 | The check script is `translations/scripts/check_translations.py`. It **only reports**: it never modifies a translation file, a glossary file or any other file. (Issue #834.) | [Implemented] |
| LNG-C12 | The translations agent runs the check script after every translation run and deals with what it reports before the run is considered finished. (Issue #834.) | [Implemented] |
| LNG-C13 | The check script may also be offered as a build target that the maintainer runs by hand. If it is, it is never part of the normal build, and its findings never make the normal build fail. (Issue #834.) | [Planned] |
| LNG-C14 | The translations agent takes key terms and their approved words **from the glossary files** and keeps no term list of its own, so the glossary files are the single place where an approved word is recorded. (Issue #834.) | [Implemented] |
| LNG-C15 | Qt Linguist phrase books may later be generated from the glossary CSV files, so that translators working in Qt Linguist see the approved words as suggestions. Not to be done now; recorded so it is not lost. (Issue #834.) | [Backlog] |
| LNG-C16 | **KDE first.** The approved translation of a key term, and Katalog's wording in general, follow KDE practice: the word KDE's translation teams use for the same concept in KDE applications (for example Dolphin or Partition Manager), found with KDE's translation search and compare tools (l10n.kde.org). Katalog departs from KDE's word only for one of three reasons. (1) **No KDE translation:** KDE has no translation for the term in that language; Microsoft's terminology is then used as a fallback. (2) **One word per term:** LNG-F13 takes priority. When KDE uses the same word for two Katalog key terms (for example Tag and Label), Tag keeps KDE's word and the other term (Label) gets a distinct word: KDE's alternative word if there is one, otherwise Microsoft's, otherwise a maintainer choice. (3) **Different meaning:** KDE's word for the English term names a different concept than Katalog's (for example KDE's "Selection" means the highlighted items, while Katalog's Selection means the devices chosen for a search); KDE's word is then not used. In every such case, the note of the term's row in that language's glossary file records the reason ("Decided …"). Reason for KDE first: Katalog aims to become an official KDE application, so its translations should already match what KDE's translation teams use. (Issue #834.) | [Implemented] |

---

## Measured evidence for `LNG-F4`

Obtained by compiling the shipped `core/language.cpp` into a standalone harness
and running it under seven locale setups. Recorded because the reporter's own path
is unknown, so the evidence for the fix is the improvement it produces, not a
reproduction of the report.

| Operating system reading language | Before | After |
|---|---|---|
| `en_GB` | Bulgarian (first entry of the list) | English (US) |
| `pt_BR` | Bulgarian (first entry of the list) | Portuguese |
| `ko_KR` (unsupported) | English (US) | English (US) |
| `bg_BG` (genuine) | Bulgarian | Bulgarian |
| `fr_FR` (genuine) | French | French |
| `en_US` (genuine) | English (US) | English (US) |
| `cs_CZ` (genuine) | Czech | Czech |

The two *Before* rows reading "Bulgarian" are the defect itself: a supported
language existed for both cases — English for `en_GB`, Portuguese for `pt_BR` —
and the old resolution reached neither.

**Issue #831 (2026-12-19) — order of preference.** *Before* is the 2026-09-21
two-pass rule (exact match over the whole list, then language part over the whole
list); *After* is the amended `LNG-F4` rule (each tag in turn, exact then language
part). The French case was measured on Linux with `LANGUAGE=en_CA:fr`, for which
Qt's UI-language list is `en-Latn-CA, en-CA, en-Latn, en, fr-Latn-FR, fr-FR,
fr-Latn, fr`: no `en_CA` is supported, so the old exact-match pass reached
`fr-FR` before the language-only pass could resolve `en` to English (US).

| Operating system reading-language list | Before | After |
|---|---|---|
| `en_CA` only | English (US) | English (US) |
| `en_CA`, then French (`LANGUAGE=en_CA:fr`) | French | English (US) |
| `fr_CA` | French | French |

**Impact on existing installs.** The language is resolved only on first run
(`LNG-F1`, `LNG-O2`). A user whose install already stored French through the old
rule keeps French until they change it in Settings; the amendment does not
rewrite a stored language.

**Limitation.** The macOS reading-language-versus-region split cannot be
reproduced on Linux, where both derive from the same environment variables: with
the reading language set to English and the region to Bulgaria, Linux reports
English. The macOS mechanism therefore remains **inferred**. This is also why the
defect never appeared on the development machine.

---

## Decisions recorded, not open items

| Item | Detail |
|------|--------|
| The list holds 29 languages, the documentation says 30 | Noted by the maintainer on 2026-09-21 and **deliberately left as it is** until further languages are added. This is a recorded decision, not drift and not a task. |
| The same unmatched-selection pattern elsewhere in K2 | The K2 Settings restore path applies the stored language to the combo a second time, with the same silent no-match behaviour. Nobody has reported it and it is **not authorised** here: `LNG-F5` covers the population path that the report points at. Recorded so a future reader does not mistake its absence for an oversight, and does not carry a sweep in behind this fix. |

---

## Known limitations

| Item | Detail |
|------|--------|
| K3: framework strings follow the system language, not Katalog's | Strings that Kirigami and the KDE Frameworks draw themselves — the section titles of the *About* page (Copyright, License, Authors, Libraries in use…) and the drawer's *Back* entry — come from the frameworks' own translation catalogs, chosen from the operating system language. Katalog's language setting only loads Katalog's own `.qm`. Example: system in French, Katalog in English → *About* titles and *Retour* in French. Noted by the maintainer on 2026-10-09 as a **known limitation**, not planned work. A probable fix (handing the chosen language to the KDE localisation layer and to the default `QLocale` at startup) was identified but **not investigated** and is **not authorised**. For documentation screenshots, start K3 with `LANGUAGE=en`. |

---

## Manual test charter

Each line is a case that must hold after any change to language resolution or to
either version's language control. Cases marked (K2) apply to the Qt Widgets
version, (K3) to the Qt Quick version.

**None of these has been walked through yet.** The 2026-09-21 repairs were built,
compiled and — for `LNG-F4` — measured in a harness, but no one has opened either
Settings page to look at the language control, and the macOS case can only be run
by a macOS tester. Until this list has been walked, the rows above mean *built*.

- **LNG-F1 / LNG-O1** (K2, K3) — Remove the stored interface language, set the
  operating system's reading language to a supported one, and start. The
  interface is in that language and the value is stored.
- **LNG-F4** (K2, K3) — Set the operating system's reading language to `en_GB`,
  remove the stored value, and start. The interface is **English**, not
  Bulgarian. Repeat with `pt_BR`: the interface is Portuguese. Repeat with an
  unsupported language such as Korean: the interface is English.
- **LNG-F4** (K2, K3, #831) — Remove the stored value, set the reading-language
  list to `en_CA` then French (Linux: `LANGUAGE=en_CA:fr`), and start. The
  interface is **English (US)**, not French. Repeat with `fr_CA` alone: French.
- **LNG-F4** (K3, macOS) — Set Preferred Languages to English and the Region to a
  country whose language Katalog supports. Remove the stored value and start. The
  interface is English. This is the reporter's case and the only test that
  exercises the inferred mechanism; it cannot be run on Linux.
- **LNG-F2** (K2, K3) — Store `cz_CZ` by hand and start. The interface is Czech
  and the stored value has become `cs_CZ`.
- **LNG-F7 / LNG-C4** (K2, K3) — Store `si_SI` by hand and start. The interface
  is Slovenian and the stored value has become `sl_SI`. Then remove the stored
  value: with the operating system's reading language set to Slovenian (`sl-SI`),
  first start picks Slovenian; with it set to Sinhala (`si-LK`), first start no
  longer picks Slovenian (Sinhala is unsupported, so English).
- **LNG-F3 / LNG-F5 / LNG-C1** (K2, K3) — Store a junk code by hand, start, then
  open Settings. The interface is English, the language control shows **English**,
  and no Bulgarian appears anywhere. Click nothing; close the application and
  inspect the stored value: it is English, never Bulgarian.
- **LNG-C2** (K2) — Start, go to Settings, and touch nothing. Quit and inspect
  the stored interface language: it is unchanged. Run this with a stored value
  that is in the list and again with one that is not — neither may be overwritten
  by the control being built.
- **LNG-C2** (K3) — The same: open the Settings page, touch nothing, quit, and
  confirm the stored value is unchanged.
- **LNG-O2** (K2, K3) — Select a language deliberately, restart, and confirm it
  is still in effect. No launch may change it back or aside.
- **LNG-C1** (K2, K3) — Code review case: after any change, no code selects a
  language by index, and none treats the first entry of the supported list as a
  default.
- **LNG-C6** (K2, K3) — No entry in the translation files is added, changed or
  removed by these repairs.
- **LNG-F6 / LNG-C7** (K2, K3) — With a non-English interface language, trigger
  core errors (e.g. import from a missing path, a device update while one is
  running) and confirm the status bar / dialog / import result shows the
  translated text. With English, the text is byte-for-byte unchanged. Code review:
  after `ninja translations_lupdate`, exactly the 20 listed sources are new in the
  `MainWindow` context, "No source collection is open." matches its existing
  entry, and no core method or signature was added or changed.
- **LNG-F8 / LNG-F10** (glossary check) — In a copy of one language's
  translation file, replace the approved word of a key term with a word listed
  as forbidden in that language's glossary file, and in another entry remove the
  key term's word altogether. Run the check script: both entries are reported,
  with language, source text and term. Restore the file: the report is clean for
  them. An inflected form of the approved word (for example a plural) is not
  reported, nor is an entry marked unfinished.
- **LNG-F9** (glossary check) — Search every translation file for "Katalog": it
  is never translated or transliterated in any language.
- **LNG-F11** (character check) — In a copy of the Serbian file, put one
  Cyrillic letter in a translation; in another language, write an accented
  letter as base letter plus separate accent mark; in a third entry, drop a `%1`.
  Run the check script: all three are reported.
- **LNG-F12** (character check) — Save a copy of a glossary file in a non-UTF-8
  encoding (for example Latin-1 with an accented word). Run the check script: the
  file is reported by name.
- **LNG-C11** (code review / run) — Record the checksums of every translation
  and glossary file, run the check script, and compare: nothing has changed.
- **LNG-C13** (build) — A normal build does not run the check script, and a
  check finding does not make the normal build fail.
- **LNG-C8 / LNG-C9 / LNG-C12 / LNG-C14** (process review) — After a
  translation run, confirm the translations agent ran the check script, took its
  key terms from the glossary files only, adopted no reporter wording that
  conflicts with the glossary, and that any change to an approved word updated
  every translation using it in the same change.
- **LNG-C16** (process review) — For a sample of key terms in a few languages,
  look up the term on l10n.kde.org in Dolphin or Partition Manager. The approved
  word in the language's glossary file matches KDE's word; where it does not,
  the glossary note records one of the three accepted reasons: KDE has no
  translation for the term (and which Microsoft term was used instead); KDE's
  word is already Tag's word, so Label got a distinct word (LNG-F13); or KDE's
  word names a different concept than Katalog's. A different word with no
  recorded reason in the note is a failure.

- **LNG-F13** (glossary check) — In a copy of one language's glossary file, give
  two different terms the same approved word. Run the check script: the file is
  reported with the language, the shared word and both terms. Restore the file:
  the report is clean for it.
