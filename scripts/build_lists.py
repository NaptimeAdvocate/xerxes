import csv
import io
import re
import unicodedata
import urllib.parse
import urllib.request
import zipfile
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCES = ROOT / "sources"
DICTIONARIES = ROOT / "dictionaries"

LEXIQUE_URL = "https://www.lexique.org/databases/Lexique/Lexique415.zip"
INSEE_URL = "https://www.insee.fr/fr/statistiques/fichier/8595130/prenoms-2025-liste_csv.zip"
INSEE_BIRTHS_URL = "https://www.insee.fr/fr/statistiques/fichier/8595130/prenoms-2025-nat_csv.zip"
WIKIDATA_QUERY = """
PREFIX wd: <http://www.wikidata.org/entity/>
PREFIX wdt: <http://www.wikidata.org/prop/direct/>
PREFIX rdfs: <http://www.w3.org/2000/01/rdf-schema#>
SELECT ?l WHERE {
  # family name, given name, male given name, female given name, unisex given name
  VALUES ?c { wd:Q101352 wd:Q202444 wd:Q12308941 wd:Q11879590 wd:Q3409032 }
  ?i wdt:P31 ?c .
  ?i rdfs:label ?l .
  FILTER(LANG(?l) IN ("mul", "en", "fr"))
}
"""
WIKIDATA_URL = "https://qlever.dev/api/wikidata?" + urllib.parse.urlencode({"query": WIKIDATA_QUERY})

TITLES = {"m", "mme", "mlle", "dr", "pr"}
COMMON_FIRST_NAME = 5000  # births in France since 1900
RARE_WORD = 5  # occurrences per million words in Lexique

LETTER = "A-Za-zÀ-ÖØ-öø-ɏḀ-ỿ"
WORD = re.compile(f"[{LETTER}]+(?:['’][{LETTER}]+)*")


def download(url, path, accept="*/*"):
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        request = urllib.request.Request(url, headers={"Accept": accept})
        with urllib.request.urlopen(request) as response:
            path.write_bytes(response.read())
    return path


def csv_rows(url, path, member, delimiter, **options):
    with zipfile.ZipFile(download(url, path)) as archive:
        name = next(name for name in archive.namelist() if name.endswith(member) and not name.startswith("__MACOSX"))
        yield from csv.DictReader(io.TextIOWrapper(archive.open(name), encoding="utf-8"), delimiter=delimiter, **options)


# lowercase no accents
def fold(word):
    word = word.lower().replace("œ", "oe").replace("æ", "ae").replace("ß", "ss").replace("’", "'")
    return "".join(c for c in unicodedata.normalize("NFD", word) if not unicodedata.combining(c))


# d'Angelo: d'angelo and angelo
def name_words(text):
    for word in WORD.findall(text):
        word = word.lower()
        for candidate in (word, re.split("['’]", word, maxsplit=1)[-1]):
            if len(candidate) >= 2:
                yield candidate


# form -> occurrences per million words
def lexique_forms():
    forms = defaultdict(float)
    rows = csv_rows(LEXIQUE_URL, SOURCES / "lexique" / "Lexique415.zip", "Lexique4.15.txt", "\t", quoting=csv.QUOTE_NONE)
    for row in rows:
        forms[row["1_Mot"]] += float(row["10_FreqMot"])
    return forms


def insee_names():
    rows = csv_rows(INSEE_URL, SOURCES / "insee" / "prenoms-2025-liste_csv.zip", "prenoms-2025-liste.csv", ";")
    return {word for row in rows for word in name_words(row["prenom"])}


# folded first name -> births in France since 1900
def insee_births():
    births = defaultdict(int)
    rows = csv_rows(INSEE_BIRTHS_URL, SOURCES / "insee" / "prenoms-2025-nat_csv.zip", "prenoms-2025-nat.csv", ";")
    for row in rows:
        for word in name_words(row["prenom"]):
            births[fold(word)] += int(row["valeur"])
    return births


def wikidata_names():
    path = download(WIKIDATA_URL, SOURCES / "wikidata" / "labels.tsv", "text/tab-separated-values")
    lines = path.read_text(encoding="utf-8").splitlines()[1:]
    return {word for line in lines for word in name_words(line.rsplit("@", 1)[0])}


def write(name, words):
    (DICTIONARIES / name).write_text("".join(f"{word}\n" for word in sorted(words)), encoding="utf-8", newline="\n")


def main():
    forms = lexique_forms()
    wikidata = wikidata_names()
    insee = insee_names()
    births = insee_births()
    names = wikidata | insee
    folded_names = {fold(name) for name in names}

    frequency = defaultdict(float)
    for form, occurrences in forms.items():
        frequency[fold(form)] += occurrences
    first_names = {name for name, count in births.items() if count >= COMMON_FIRST_NAME and frequency[name] < RARE_WORD}

    standalone = {form for form in forms if WORD.fullmatch(form)}
    parts = {part for form in forms if not WORD.fullmatch(form) for part in WORD.findall(form)} - standalone
    left_out = {form for form in standalone if fold(form) in first_names}
    base = (standalone - left_out) | {part for part in parts if fold(part) not in folded_names} | TITLES

    write("base.txt", base)
    write("names.txt", names)

    folded_insee = {fold(name) for name in insee}
    covered = len(folded_insee & {fold(name) for name in wikidata}) / len(folded_insee)
    print(f"base.txt: {len(base)} words, {len(left_out)} common first names left out")
    print(f"names.txt: {len(names)} names")
    print(f"INSEE first names already in Wikidata: {covered:.1%}")


main()
