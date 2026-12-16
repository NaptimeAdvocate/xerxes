# xerxes

Xerxes is an anonymizer for French text.
It could also work with other languages with a bit of tweaking
with the way words are handled and changing name lists.

This project's name is a reference to the excellent Deftones song.

> **Warning:** xerxes does not guarantee that all personal data is removed.
> Review the output before sharing it. You remain responsible for the data you process.
> For instance, a surname that is also a common French word (Petit) at the start
> of a sentence is kept, unless it appears capitalized mid-sentence elsewhere in the file.

#### How does it work ?

There's two modes:
- complete anonymization: sensitive data is `[ANONYMIZED]`.
- pseudo anonymization: names are tagged as `[PERSON-nnnnnnn]` and other words as `[ANONYMIZED-nnnnnnn]`.

Since we may sometimes want specific words outside of our dictionary to remain readable
even in the anonymized/pseudo anonymized outputs, you can go through a setup phase where
you provide a sample document similar to what you'll want to anonymize and you'll be 
shown words that would otherwise be anonymized and be able to add them in a dictionary 
(specific.txt) that will store the specific terminology.

## Build

Needs CMake 3.20+, Ninja and a C++20 compiler with `<format>` (GCC 13+, Clang 17+).

```
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Then run `build/xerxes` (`build\xerxes.exe` on Windows) and type `HELP`:

```
xerxes> SETUP "calls/sample.txt"
xerxes> PSEUDO "calls/monday.txt" OUTPUT "out/monday.txt"
saved to out/monday.txt
```

## Commands

| Command | Effect |
|---|---|
| `HELP` | command list |
| `SETUP "sample"` | review of unknown words in a sample. Accepted words are added to `specific.txt` |
| `UNKNOWN "sample"` | unknown words of a sample, without review |
| `ANON "in" OUTPUT "out" [REMNUM] [REMDATE]` | sensitive words -> `[ANONYMIZED]` |
| `PSEUDO "in" OUTPUT "out" [REMNUM] [REMDATE]` | names -> `[PERSON-nnnnnnn]`, other sensitive words -> `[ANONYMIZED-nnnnnnn]` |
| `KEEP "word" ...` / `UNKEEP "word" ...` | one or more words in / out of `specific.txt` |
| `DENY "word" ...` / `UNDENY "word" ...` | one or more words in / out of `denied.txt` |
| `SPECIFIC` / `DENIED` | words of `specific.txt` / `denied.txt` |
| `EXIT` | exit |

Folder as `"in"`: each file in it -> `001.txt`, `002.txt`... in the `"out"` folder, in alphabetical order, subfolders skipped. The original names are only shown in the console.

Input files must be UTF-8 text, anything else is refused. A folder run stops at the first refused file.

`REMNUM`: numbers -> `[ANONYMIZED]`. Without the `REMNUM` argument numbers are kept.

`REMDATE`: dates (`12/03/1985`, `12-03-1985`, `1985-03-12`, `12/03`, `1er janvier 2020`, `mars 2024`) -> `[ANONYMIZED]`. Without the `REMDATE` argument dates are kept.

## Word lists

The word lists are `dictionaries/`, UTF-8, one word per line, case + accents are ignored.

| File | Content |
|---|---|
| `base.txt` | French dictionary, without common first names rare as words |
| `names.txt` | first names and surnames, all origins |
| `grammatical.txt` | articles, pronouns, prepositions, conjunctions |
| `specific.txt` | words accepted during SETUP or with KEEP |
| `denied.txt` | words always anonymized, added with DENY |

`base.txt` and `names.txt` generated from the sources below, downloaded into `sources/`:

```
python scripts/build_lists.py
```

## Rules

Per word, first match:

0. in `denied.txt` -> anonymized, PERSON if in `names.txt`
1. in `specific.txt` -> kept
2. in `grammatical.txt`, or a title (`Monsieur`, `Mme`, `Dr`...) -> kept
3. in `names.txt` only -> PERSON
4. in `names.txt` and `base.txt`, capitalized, and either a common first name (`Pierre`, `Marie`...) or capitalized mid-sentence somewhere in the file -> PERSON
5. in `base.txt` -> kept
6. anything else -> anonymized

- Capitalized word after a title (`Madame Fourchette`): counts as in `names.txt` for the whole file.
- Always anonymized: emails (anything with `@`), websites, phone numbers (10+ digits), identifiers (`ID4521`, `AB-123-CD`, `4521-A`).
- Street names after a number and `rue`, `avenue`, `boulevard`...: `14 rue de la Paix, Paris` -> `14 rue de la [ANONYMIZED], Paris`.
- Kept unless `REMNUM`: numbers, including stuff like `1er` and `14h30`.
- Elisions split: `c'est` -> `c'` + `est`.
- Expressions in `specific.txt` or `denied.txt` (`Crédit Agricole`): matched as a whole, before single words, space or `-`.
- Sentence start: line start, or after `.` `!` `?` `…` `:`, except after `M.` `Mme.` `Mlle.` `Dr.` `Me.` `Pr.`
- Names separated by a space or `-` (`Jean-Pierre Martin`) -> one tag.
- PSEUDO: 7 random digits, unique and consistent within a file

## Credits

Sources retrieved on 2026-12-01.

- `base.txt`: derived from [Lexique 4.15](http://www.lexique.org), licence [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/), `base.txt` under the same licence.
  New, B., Pallier, C., Schalchli, G., Bourgin, J., & Gimenes, M. (2026). Lexique 4: A major upgrade of the "Lexique" French lexical database. *Behavior Research Methods*, 58(5), 140.
- `names.txt`:
  - [Wikidata](https://www.wikidata.org) family names and given names, [CC0](https://creativecommons.org/publicdomain/zero/1.0/), queried through [QLever](https://qlever.dev).
  - Source : Insee, [Fichier des prénoms, édition 2025](https://www.insee.fr/fr/statistiques/8595130), mise à jour du 16/07/2026, [Licence Ouverte 2.0](https://www.etalab.gouv.fr/licence-ouverte-open-licence/). Also used for `base.txt` and the common first names in `anonymizer.cpp`: births per first name.

## License

- Code and `grammatical.txt`: [MIT](LICENSE).
- `base.txt`: CC BY-SA 4.0.
- `names.txt`: CC0 (Wikidata) and Licence Ouverte 2.0 (INSEE).
