# Notes for translators

Katalog's key words (Collection, Device, Catalog, Tag, Label…) must be translated the same way everywhere in the app.
The approved word for each language is in `glossary/<language>.csv`. What each term means is in `glossary/terms.csv`.

## Rules

- **KDE first.** Use the word KDE applications use in your language (Dolphin, Partition Manager, digiKam, KDE Frameworks menus). Katalog aims to become an official KDE application. Use Microsoft's terminology only when KDE has no word for the term.
- **One word per term.** Two key terms never share the same approved word in one language, even when KDE itself uses the same word for both (KDE can do that because the terms live in separate apps, but Katalog shows them together).
- **Tag versus Label.** *Tag* is a keyword the user puts on files; *Label* is the disk name reported by the system. Tag keeps KDE's word; Label takes another word KDE uses for it, or Microsoft's term when KDE has none.
- **Avoid "volume"** in the Label translation where possible.
- **"Katalog" is never translated.**
- Serbian is written in Latin script only. KDE's Serbian files are in Cyrillic: convert their words to Latin.

## Glossary file columns

`term, approved, stems, forbidden, note`. Several values in one cell are separated by `|`.
A note starting with "Decided" is a maintainer decision; "To review" means the word has not been confirmed yet.

## Open points

### Tag and Label (resolved 2026-12-19)

No language shares a word between Tag and Label any more. Where KDE uses one word for both, Label received another word:
Bulgarian Надпис, Greek Επιγραφή, Spanish Rótulo, Hungarian Felirat, Slovenian Napis, Ukrainian Напис (Ukrainian Tag moved to KDE's Мітка).
These Label words are Katalog's choice, not KDE's: native speakers are welcome to propose better ones.

### Side effects to keep in mind

- Finnish: with KDE's "Luettelo" for Catalog, "luettelo" also appears in "tiedostoluettelo" (file list).
- Some glossary words were corrected after the first alignment because they did not match the app (Chinese 收藏 → 集合, Portuguese Selecção → Seleção, Slovak/Serbian plural → singular, Latvian Izvēle → Atlase, Croatian Pohranište → Pohrana).

### KDE words not adopted (2026-12-19), and why

- **Folder** in Estonian (Kataloog), Polish (Katalog) and Swedish (Katalog): it would clash with *Catalog*.
- **Selection** (bg, da, id, lt, lv, pl, sl, sv, uk, zh): in KDE it means highlighted items; Katalog's Selection means the devices chosen for a search. The meaning differs.
- **Search as a verb** (cs Hledat, fi Etsi, lt Ieškoti, ro Caută, sl Poišči, sr Тражи): KDE's button words. The page name stays a noun; the verb form is accepted on buttons.
- **Duplicates as "Find duplicates"** (da, et, nl): an action, not the term.
- **Weak or unclear KDE data:** Chinese Collection (a digiKam photo-album word) and Catalog 编目 (found once); Finnish Path (tie between Polku and Sijainti); Hindi Settings.
- **Portuguese spelling:** KDE's pt files use the pre-1990 spelling (Colecção); Katalog keeps the current spelling (Coleção).

### Not yet measured

- **Hindi**: most words could not be checked against existing translations or KDE.
- **Storage, Virtual device, Explore, Snapshot**: KDE has no matching term; Microsoft's terminology is the fallback.
- Rows marked "To review" in the glossary files.

## Where KDE translations come from

KDE translation files can be read at `https://websvn.kde.org/trunk/l10n-kf6/<language>/messages/<module>/<file>.po?view=co`, or searched at https://l10n.kde.org.
The 2026-12-19 comparison used: dolphin, partitionmanager, kpmcore, digikam, kio6, baloowidgets5, kup, kxmlgui6, kconfigwidgets6, kconfig6_qt, elisa.
