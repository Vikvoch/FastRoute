"""Build resources/translations/<lang>.json from the original QuickRoute resources.

Usage: python tools/gen_translations.py <tsv-dir>

<tsv-dir> contains en.tsv and <lang>.tsv files with lines "resourceStream<TAB>key<TAB>value"
(value escaped: \\n, \\r, \\t, \\\\), dumped from the original assemblies (neutral) and their
satellite assemblies (<lang>/*.resources.dll) with System.Resources.ResourceReader.
For every localized string the English text (same stream minus the culture suffix, same key)
is mapped to the translated text. FastRoute installs a QTranslator that translates by source
text, so these tables cover both fr::Strings::* and UI labels.
"""
import json
import re
import sys
from pathlib import Path

LANGS = ['de', 'fi', 'fr', 'it', 'lt', 'no', 'ru', 'sv']
SKIP_KEY = re.compile(r'^>>|\.(Name|Type|Parent|ZOrder)$')


def unescape(s: str) -> str:
    out, i = [], 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            n = s[i + 1]
            out.append({'n': '\n', 'r': '\r', 't': '\t', '\\': '\\'}.get(n, n))
            i += 2
        else:
            out.append(c)
            i += 1
    return ''.join(out)


def load(path: Path) -> dict:
    table = {}
    for line in path.read_text(encoding='utf-8').splitlines():
        parts = line.split('\t')
        if len(parts) != 3 or SKIP_KEY.search(parts[1]):
            continue
        table[(parts[0], parts[1])] = unescape(parts[2])
    return table


def main() -> None:
    tsv = Path(sys.argv[1])
    english = load(tsv / 'en.tsv')
    outdir = Path(__file__).resolve().parent.parent / 'resources' / 'translations'
    outdir.mkdir(parents=True, exist_ok=True)
    for lang in LANGS:
        result = {}
        for (stream, key), text in load(tsv / f'{lang}.tsv').items():
            base = stream[: -len('.' + lang)] if stream.endswith('.' + lang) else stream
            src = english.get((base, key))
            if not src or not text or src == text or not src.strip():
                continue
            result.setdefault(src, text)
            if '&' in src:  # WinForms mnemonics: also register the variant without them
                result.setdefault(src.replace('&', ''), text.replace('&', ''))
        (outdir / f'{lang}.json').write_text(json.dumps(result, ensure_ascii=False, indent=0, sort_keys=True),
                                             encoding='utf-8')
        print(lang, len(result))


if __name__ == '__main__':
    main()
