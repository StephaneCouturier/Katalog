---
id: SpecSearchDuplicates
title: Search Duplicates
description: Requirements for the Duplicates option of the Search — exact duplicates (current) and similar-name duplicates (planned)
version: "3.1"
---

# SEARCH DUPLICATES

![Status](https://img.shields.io/badge/Status-Draft-orange) ![Version](https://img.shields.io/badge/Version-3.1-blue) ![Implementation](https://img.shields.io/badge/Implementation-planned-lightgrey)

## Context

The Search *Duplicates* option finds files that are probably the same file in
several places. Up to 3.0 a duplicate is defined by **exact equality** on the
fields ticked in *On*. That misses the most common real-world case for media
libraries: the same song, film or document saved twice under **differently
written names**:

```
01 - Queen - Bohemian Rhapsody (1975).mp3
Bohemian Rhapsody - Queen [Remastered 2011].flac
```

These files share no exact field (name, size, date or checksum), so no exact
duplicate search can pair them. This page was created on 2026-12-14 at the
user's request ("find similar files / potential duplicates, not in exact terms").
It records the exact behaviour already shipped (the baseline) and specifies the
**similar-name** extension.

**Terminology.** The technical terms are *near-duplicate detection* or
*similar-name matching*. On the form, the extension appears as a `≈` sign next
to *Name*, following the `=` / `≠` pattern already used for *Checksum*.

**Related.** Name normalisation is shared with the fuzzy search
(`SpecSearchList.md`, *Approximate match*). The results page is owned by
`SpecSearchResults.md`.

---

## Baseline — exact duplicates (shipped)

Recorded as shipped in K2 2.12 and K3 3.0. Nothing in this section changes.

| Aspect | Behaviour |
|--------|-----------|
| On | *Name*, *Size*, *Date*, *Checksum* (`=` / `≠`). At least one box is always ticked; *Name* is ticked by default. |
| Rule | Files are duplicates when every ticked field is **equal**. With *Checksum ≠*: equal on the other ticked fields, but with different checksums. With *Checksum* (`=` or `≠`), files without a checksum are left out. |
| Scope: *Within selected device* | Applied to the **current search results**: the results are copied to `filetemp`, and the groups are computed by SQL `GROUP BY` on the ticked fields, keeping groups of 2 or more. |
| Scope: *Compare two devices* | Applied to **all files of the two devices' catalogs**, through a SQL join between them. Returns the files of either device that have a match in the other. |
| Results | The usual results list, sorted by the grouping fields so that the members of a group are adjacent. There is no group column. |
| History | `search.duplicates_*` columns (checked, name, size, date_modified, checksum, checksum_equal, compare_checked, device1_ID, device2_ID). |

---

## Similar-name duplicates (planned)

### Design summary

- *Name* gets an `=` / `≈` selector. `=` is today's behaviour and the default. `≈`
  means "similar name".
- Similarity is a **score from 0 to 100 %** computed on the **words** of the two
  names. Word order is ignored, and each word is **weighted by its rarity** in the
  set being compared.
- Two files are similar when their score is **≥ the threshold** (a percentage
  next to `≈`, 65 % by default).
- *Size*, *Date* and *Checksum* keep their exact meaning, and are combined with
  `≈` by AND.
- An optional **Duration** check (*On* row, available with `≈` only) also
  requires the durations to be within a tolerance (± 2 s by default). This is the
  strongest extra signal for music and video.
- Results are shown **in groups**, with the similarity of each file.

### Scoring

1. **Words.** Each name is normalised with the *Normalisation* rules of
   `SpecSearchList.md` (case and accents removed; `_`, `-`, `.` and whitespace
   become spaces). The text is then split into words on spaces and on brackets
   `()[]{}`. The extension is removed first.
2. **Ignored words.**
   - Numbers of 1 or 2 digits (track numbers, disc numbers) are dropped.
   - Single letters are dropped.
   - Longer numbers (years, camera counters) are kept.
3. **Weight.** A word's weight is `ln(N / df)`, where `N` is the number of names
   being compared and `df` the number of those names that contain the word (IDF).
   Common words therefore count for little, with no stop-word list:
   - a recurring artist name,
   - `remastered`, `live`, `feat`,
   - `img`, `dsc`.
4. **Score.** The weight of the words both names share, divided by the weight of
   all the words that appear in either name (weighted Jaccard), × 100.
5. A name with no word left after step 2 is not compared.

Worked example, in a music collection where `queen` is common and `rhapsody` rare:

| Pair | Shared words | Outcome |
|------|-------------|---------|
| `01 - Queen - Bohemian Rhapsody (1975)` / `Bohemian Rhapsody - Queen [Remastered 2011]` | bohemian, rhapsody, queen | high score: listed |
| `Queen - Bohemian Rhapsody` / `Queen - Another One Bites the Dust` | queen (common) | low score: not listed |
| `IMG_1234` / `IMG_1235` | img (common) | low score: not listed |

### Groups

- Two similar files are linked, and a **group** is a set of files connected by
  links (connected components).
- Each file shows its **highest score** with any other member of its group.
- Groups are sorted by their highest score, descending. Inside a group, files
  are sorted by score, descending, then by name.
- **Known limitation (chaining):** A ≈ B and B ≈ D put A and D in one group even
  when A and D are not similar to each other. A higher threshold reduces it. It
  is accepted for this phase, and the per-file score shows how close each file is.

### Scope

| Scope | Names compared | `N` and `df` computed on |
|-------|---------------|--------------------------|
| Within selected device | the current search results | the current search results |
| Compare two devices | the files of device 1 against the files of device 2; pairs within one device are not formed | the files of both devices |

### Scale

- Comparing every pair is quadratic and is not done.
- An inverted index (word → files) gives the candidate pairs: only names that
  share at least one word are scored.
- Words found in more than a fixed share of the names (the cap is set from
  measurement) are not used to form candidates. They still count in the score.

### UI (K3)

On the *On* row of *Duplicates*:

| Control | Behaviour | New string |
|---------|-----------|------------|
| `=` / `≈` combo before *Name* | Same pattern as the *Checksum* `=` / `≠` combo; enabled when *Name* is ticked | none (symbols) |
| Threshold spin box, `%` suffix, 30–100, default 65 | Visible when `≈` is selected | none (`%` is a symbol) |
| *Duration* check box | Visible when `≈` is selected | reuses the existing `Duration` string |
| Tolerance spin box, `± … s`, 0–30, default 2 | Enabled when *Duration* is ticked | **`s` unit suffix: approval pending** |

Results page (owned by `SpecSearchResults.md`): a **Similarity** column (`nn %`)
and a visual separation between groups, shown only for a similar-name search.
**The column title is a new string: approval pending.**

### Storage and compatibility

- **History:** new columns in `search`:
  - `duplicates_name_similar` (NUMERIC 0/1)
  - `duplicates_similarity` (NUMERIC, percent)
  - `duplicates_duration` (NUMERIC 0/1)
  - `duplicates_duration_tolerance` (NUMERIC, seconds)

  `duplicates_name` stays 1 when `≈` is used. The columns are added by the **same
  new 3.1 migration** as `search.text_approximate` (`SpecSearchList.md`
  SRL-C17), never by editing `runMigration_3_0`.
- **Memory mode:** the history file gets the four columns appended last. The
  loader accepts files without them and reads them as off or default.
- **K2:** no UI change (maintenance mode). A similar-name entry restored in K2
  runs as an exact-name duplicates search. This limitation is documented on the
  user page.
- **Impact on existing collections:** one schema migration that adds columns; no
  data is rewritten. Settings `.ini`: nothing new.

---

## Scope at a glance

| | |
|---|---|
| **In scope** | `≈` on *Name* with a threshold, optional Duration tolerance, grouped results with a similarity per file, history save/restore, both scopes |
| **Out of scope** | Typo tolerance inside words; audio tags (artist/title) as an alternative to the name; similar size; changes to exact duplicates; *Differences*; K2 UI |
| **Applies to** | K3 3.1 |
| **Depends on** | The normalisation of `SpecSearchList.md` (SRL-C16); the 3.1 migration; approval of the strings and of the core change (SDU-C1) |

## Operational requirements — *why / for whom*

| ID | Requirement | Status |
|----|-------------|--------|
| SDU-O1 | A user finds files that are probably the same item saved under differently written names (order, separators, extra words, accents). | [Planned] |
| SDU-O2 | A music or video collector confirms a likely duplicate with its duration, without needing checksums. | [Planned] |
| SDU-O3 | A user sees how close each listed file is, to decide what to keep. | [Planned] |
| SDU-O4 | A user who keeps *Name* on `=` gets exactly today's duplicates. | [Planned] |

## Functional requirements — *what the system does*

| ID | Requirement | Status |
|----|-------------|--------|
| SDU-F1 | *Name* has an `=` / `≈` selector; `=` is the default and behaves as the baseline. | [Planned] |
| SDU-F2 | With `≈`, two files are similar when their score (*Scoring*) is ≥ the threshold (30–100 %, default 65). | [Planned] |
| SDU-F3 | Ticked *Size*, *Date* and *Checksum* (`=` / `≠`) apply to a similar pair with their baseline meaning, combined by AND. | [Planned] |
| SDU-F4 | With `≈` and *Duration* ticked, a pair also needs durations within ± tolerance (0–30 s, default 2), using the audio duration, or else the video duration. A file without a duration cannot be part of a pair. | [Planned] |
| SDU-F5 | Similar pairs form groups (*Groups*). The results list each group's files together and show each file's highest score in a Similarity column. | [Planned] |
| SDU-F6 | Both scopes apply as described in *Scope*; in *Compare two devices*, only pairs across the two devices are formed. | [Planned] |
| SDU-F7 | The similar-name settings are saved to search history and restored with the other criteria. | [Planned] |
| SDU-F8 | Stopping or pausing the search works during scoring exactly as during the rest of the search. | [Planned] |

## Constructional requirements — *how it is built / limits / MUST-NOTs*

| ID | Requirement | Status |
|----|-------------|--------|
| SDU-C1 | Word extraction, weighting, scoring and grouping live in `core/`. The normalisation is the one function shared with the fuzzy search (SRL-C16), never a copy. **Core change: approval pending.** | [Planned] |
| SDU-C2 | Scoring is done in C++, not in SQL, so it behaves the same in Memory, File and Hosted modes. | [Planned] |
| SDU-C3 | Candidate pairs come from an inverted index (*Scale*). An all-pairs comparison is forbidden. | [Planned] |
| SDU-C4 | The durations needed by SDU-F4 MUST be carried into the set being compared. Today *Within selected device* copies no duration to `filetemp`. | [Planned] |
| SDU-C5 | With *Name* on `=`, the baseline SQL paths run unchanged. | [Planned] |
| SDU-C6 | The cost MUST be measured on a large collection (both scopes, several thresholds) and the figures recorded here before the status moves to Implemented. The candidate cap of *Scale* is set from that measurement. | [Planned] |
| SDU-C7 | The history columns are added by the new 3.1 migration, shared with SRL-C17. The Memory-mode history loader accepts files without them. | [Planned] |
| SDU-C8 | The feature MUST add no new library and no new translatable string other than those marked *approval pending* above. | [Planned] |

## Manual test charter

- **SDU-O4 / SDU-C5** — Run exact duplicate searches (each *On* combination, both scopes). Results are identical to 3.0.
- **SDU-F2** — With the three names of the worked example, plus 20 other `Queen - …` files: the two *Bohemian Rhapsody* files form one group; no `Queen - …` pair is listed at 65 %.
- **SDU-F2** — `IMG_1234.jpg` … `IMG_1299.jpg`: no group at 65 %.
- **SDU-F3** — `≈` + *Size*: two similar names with different sizes are not listed; with equal sizes they are.
- **SDU-F4** — `≈` + *Duration* ± 2 s: similar names with durations 354 s and 355 s are listed; 354 s and 360 s are not; a file with no duration is not listed.
- **SDU-F5** — Three files A ≈ B ≈ C form one group, adjacent in the results, each with its highest score.
- **SDU-F6** — *Compare two devices* with a similar pair inside device 1 only: not listed. With one file in each device: listed.
- **SDU-F7** — Restore a similar-name search from history: `≈`, threshold, *Duration* and tolerance come back, and the results are the same.
- **SDU-C7** — Open a 3.0 collection in File, Memory and Hosted modes: it migrates once; older history entries restore with `=`.
- **SDU-C6** — Time a similar-name search on the largest test collection; record the figures here.
