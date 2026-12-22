#!/usr/bin/env python3
"""
check_translations.py — report-only check of Katalog's translations (issue #834).

It never modifies any file (SpecLanguages.md LNG-C11). It reports:

  Glossary  (translations/glossary/*.csv)
    - a glossary file that is not valid UTF-8 (LNG-F12)
    - a term that does not exist in terms.csv
    - two key terms sharing the same approved word in one language (LNG-F13)

  Translations  (translations/Katalog_<lang>.ts, finished translations only)
    - key term: the English source contains a key term, but the translation
      contains none of the accepted forms ("stems") of its approved word (LNG-F8/F10)
    - forbidden: the translation contains a word the glossary rejects for a
      key term found in the source (LNG-F10). The source match is wider here:
      word forms (tagged, Searching), "Back up", camelCase parts (NewCatalog)
    - Katalog: the source contains "Katalog" but the translation does not (LNG-F9)
    - script: a letter from an alphabet the language does not use, or a word
      mixing look-alike alphabets: Latin, Cyrillic, Greek (LNG-F11)
    - NFC: text not in Unicode NFC form (LNG-F11)
    - placeholders / markup: %1, %2… or <tags> differ from the source (LNG-F11)

The same English source appears in several contexts (K2 and K3 screens): each
(source, translation) pair is reported once.

Usage (from any directory):
    python3 translations/scripts/check_translations.py              # full report
    python3 translations/scripts/check_translations.py --summary    # counts only
    python3 translations/scripts/check_translations.py --lang fr_FR --check term
    python3 translations/scripts/check_translations.py --ts-dir /some/draft --glossary-dir /some/draft/glossary

Exit status: 0 when nothing is reported, 1 otherwise. Glossary matching ignores
case and accents and works by substring, so compound words (e.g. German) still match.
"""

import argparse
import collections
import csv
import re
import sys
import unicodedata
import xml.etree.ElementTree as ET
from pathlib import Path

sys.dont_write_bytecode = True

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
TS_DIR = REPO_ROOT / "translations"
GLOSSARY_DIR = TS_DIR / "glossary"

# Alphabets each language may use. Latin is allowed everywhere for product and
# technical names (Katalog, KDE, SHA-256…), except where the language itself
# is written in Latin: then any other alphabet is an error.
NON_LATIN = {
    "bg_BG": {"CYRILLIC"}, "uk_UA": {"CYRILLIC"}, "el_GR": {"GREEK"},
    "hi_IN": {"DEVANAGARI"},
    "ja_JP": {"CJK", "HIRAGANA", "KATAKANA", "FULLWIDTH", "HALFWIDTH", "IDEOGRAPHIC"},
    "zh_CN": {"CJK", "FULLWIDTH", "HALFWIDTH", "IDEOGRAPHIC"},
}
ALPHABETS = {"LATIN", "CYRILLIC", "GREEK", "DEVANAGARI", "CJK", "HIRAGANA",
             "KATAKANA", "FULLWIDTH", "HALFWIDTH", "IDEOGRAPHIC", "ARABIC",
             "HEBREW", "SINHALA", "ARMENIAN", "GEORGIAN", "THAI", "HANGUL"}

PLACEHOLDER_RX = re.compile(r"%L?\d+|%n")
TAG_RX = re.compile(r"</?\s*([A-Za-z][A-Za-z0-9]*)")


def alphabet(ch):
    """Alphabet of a letter, from its Unicode name (None for non-letters)."""
    if not ch.isalpha():
        return None
    first = re.split(r"[ -]", unicodedata.name(ch, "UNKNOWN"))[0]
    # Letters without an alphabet in their name (ª º, the Japanese long-vowel
    # mark ー…) belong to no alphabet and are never reported.
    return first if first in ALPHABETS else None


def source_pattern(term):
    """English pattern for a key term: the word, its plural, word-bounded."""
    t = re.escape(term.lower()).replace(r"\ ", r"\s+")
    if term == "Catalog":
        t = r"catalog(?:ue)?"
    if term.endswith("s"):
        # Plural terms (Duplicates, Settings…) also match "duplicate(s)", but not
        # the singular alone: "Duplicate" is a verb (copy a backup link).
        return re.compile(r"\b" + t + r"\b|\b" + t[:-1] + r"\(s\)")
    return re.compile(r"\b" + t + r"(?:s|es)?\b")


def loose_source_pattern(term):
    """Wider English pattern, used only for the forbidden-word check: any word
    starting with the term (tagged, Searching, pathname), a space or hyphen
    inside it ("Back up"), and camelCase parts (NewCatalog, see split_camel).
    The approved-stem check keeps source_pattern: a verb form such as "tagged"
    may be translated without the noun's stem."""
    t = re.escape(term.lower()).replace(r"\ ", r"\s+")
    if term == "Catalog":
        t = r"catalog"
    elif term == "Backup":
        t = r"back[\s-]?up"
    return re.compile(r"\b" + t + r"\w*")


def split_camel(text):
    """'NewCatalog' -> 'New Catalog', so a camelCase part starts a word."""
    return re.sub(r"(?<=[a-z])(?=[A-Z])", " ", text)


def fold(text):
    """Lower case without accents, for word matching: the accent of a word can
    move when it is declined (Greek κατάλογος → καταλόγου)."""
    decomposed = unicodedata.normalize("NFD", text.lower())
    return unicodedata.normalize("NFC", "".join(c for c in decomposed if not unicodedata.combining(c)))


def split(cell):
    return [fold(v.strip()) for v in cell.split("|") if v.strip()]


# ---------------------------------------------------------------- glossary

def load_glossary(findings):
    terms_path = GLOSSARY_DIR / "terms.csv"
    known = []
    for row in csv.DictReader(terms_path.read_text(encoding="utf-8").splitlines()):
        known.append(row["term"])
    glossaries = {}
    for path in sorted(GLOSSARY_DIR.glob("*_*.csv")):
        lang = path.stem
        raw = path.read_bytes()
        try:
            text = raw.decode("utf-8")
        except UnicodeDecodeError as e:
            findings[lang]["glossary"].append(f"{path.name} is not valid UTF-8 ({e}).")
            continue
        rows = {}
        for row in csv.DictReader(text.splitlines()):
            term = row.get("term", "")
            if term not in known:
                findings[lang]["glossary"].append(f"{path.name}: unknown term {term!r} (not in terms.csv).")
                continue
            rows[term] = {
                "approved": (row.get("approved") or "").strip(),
                "stems": split(row.get("stems") or ""),
                "forbidden": split(row.get("forbidden") or ""),
            }
        by_word = collections.defaultdict(list)
        for term, r in rows.items():
            if r["approved"]:
                by_word[r["approved"].lower()].append(term)
        for word, terms in by_word.items():
            if len(terms) > 1:
                findings[lang]["shared word"].append(
                    f"{' and '.join(terms)} share the approved word {word!r}.")
        glossaries[lang] = rows
    return known, glossaries


# ------------------------------------------------------------ translations

def ts_pairs(path):
    """Unique (source, translation text) pairs of finished translations."""
    seen = set()
    for msg in ET.parse(path).getroot().iter("message"):
        src = msg.findtext("source") or ""
        tr = msg.find("translation")
        if tr is None or tr.get("type") in ("unfinished", "vanished", "obsolete"):
            continue
        forms = [f.text or "" for f in tr.findall("numerusform")] or [tr.text or ""]
        for text in forms:
            if text.strip() and (src, text) not in seen:
                seen.add((src, text))
                yield src, text


def check_language(lang, path, known, glossary, findings, wanted):
    allowed = NON_LATIN.get(lang, set())
    patterns = {t: source_pattern(t) for t in known if t != "Katalog"}
    loose = {t: loose_source_pattern(t) for t in known if t != "Katalog"}
    for src, text in ts_pairs(path):
        low_src, low = src.lower(), fold(text)
        loose_src = split_camel(src).lower()
        quoted = src if len(src) <= 90 else src[:87] + "..."

        if "term" in wanted and glossary:
            for term, rx in patterns.items():
                g = glossary.get(term)
                if not g or not loose[term].search(loose_src):
                    continue
                if (rx.search(low_src) and g["stems"]
                        and not any(s in low for s in g["stems"])):
                    findings[lang]["key term"].append(
                        f"[{term} → {g['approved']}] {quoted!r} → {text!r}")
                bad = [w for w in g["forbidden"] if w in low]
                if bad:
                    findings[lang]["forbidden"].append(
                        f"[{term}: {', '.join(bad)}] {quoted!r} → {text!r}")

        if "katalog" in wanted and "Katalog" in src and "Katalog" not in text:
            findings[lang]["Katalog"].append(f"{quoted!r} → {text!r}")

        if "chars" in wanted:
            if unicodedata.normalize("NFC", text) != text:
                findings[lang]["NFC"].append(f"{quoted!r} → {text!r}")
            for word in re.findall(r"\w+", text):
                alphs = {a for a in map(alphabet, word) if a}
                foreign = {a for a in alphs if a != "LATIN" and a not in allowed}
                if foreign:
                    findings[lang]["script"].append(
                        f"word {word!r} uses {', '.join(sorted(foreign)).lower()} letters: {text!r}")
                # Latin next to CJK is normal (no spaces: "设备ID"); only mixes of
                # look-alike alphabets (Latin, Cyrillic, Greek) are errors.
                elif len(alphs & {"LATIN", "CYRILLIC", "GREEK"}) > 1:
                    findings[lang]["script"].append(
                        f"word {word!r} mixes {', '.join(sorted(alphs)).lower()} letters: {text!r}")
            if sorted(PLACEHOLDER_RX.findall(src)) != sorted(PLACEHOLDER_RX.findall(text)):
                findings[lang]["placeholders"].append(f"{quoted!r} → {text!r}")
            src_tags = sorted(t.lower() for t in TAG_RX.findall(src))
            if src_tags and src_tags != sorted(t.lower() for t in TAG_RX.findall(text)):
                findings[lang]["markup"].append(f"{quoted!r} → {text!r}")


def main():
    ap = argparse.ArgumentParser(description="Report-only check of Katalog translations (#834).")
    ap.add_argument("--lang", action="append", help="only these languages (e.g. fr_FR); repeatable")
    ap.add_argument("--check", action="append", choices=["term", "katalog", "chars"],
                    help="only these translation checks; repeatable (default: all)")
    ap.add_argument("--summary", action="store_true", help="print counts only")
    ap.add_argument("--ts-dir", help="check the .ts files in this folder instead (e.g. a draft copy)")
    ap.add_argument("--glossary-dir", help="use the glossary in this folder instead")
    args = ap.parse_args()
    global TS_DIR, GLOSSARY_DIR
    if args.ts_dir:
        TS_DIR = Path(args.ts_dir)
    if args.glossary_dir:
        GLOSSARY_DIR = Path(args.glossary_dir)
    wanted = set(args.check or ["term", "katalog", "chars"])

    findings = collections.defaultdict(lambda: collections.defaultdict(list))
    known, glossaries = load_glossary(findings)

    for path in sorted(TS_DIR.glob("Katalog_*.ts")):
        lang = path.stem[len("Katalog_"):]
        if lang == "en_US" or (args.lang and lang not in args.lang):
            continue
        try:
            check_language(lang, path, known, glossaries.get(lang, {}), findings, wanted)
        except ET.ParseError as e:
            findings[lang]["file"].append(f"{path.name} does not parse: {e}")

    if args.lang:
        findings = {k: v for k, v in findings.items() if k in args.lang}
    total = 0
    kinds = sorted({k for v in findings.values() for k in v})
    print("Language  " + "  ".join(f"{k:>12}" for k in kinds))
    for lang in sorted(findings):
        counts = [len(findings[lang].get(k, [])) for k in kinds]
        total += sum(counts)
        print(f"{lang:<8}  " + "  ".join(f"{c:>12}" for c in counts))
    print(f"\nTotal: {total}")
    if not args.summary:
        for lang in sorted(findings):
            for kind in sorted(findings[lang]):
                items = findings[lang][kind]
                print(f"\n== {lang} — {kind} ({len(items)})")
                for item in items:
                    print("  " + item)
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
