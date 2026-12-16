"""Write docs/API.md from include/vishwamitra_vedh.h: section headings,
the comment before each declaration, and the declarations themselves."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    text = (ROOT / 'include' / 'vishwamitra_vedh.h').read_text()
    body = text[text.index('extern "C" {') + len('extern "C" {'):text.rindex('#if defined(__cplusplus)')]
    body = body.replace('#endif\n', '', 1)
    out = ['# Vishwamitra Vedh C API', '',
           'Generated from `include/vishwamitra_vedh.h` by `tools/generate_api_docs.py`.',
           'All times are Julian days in UT unless stated; angles are degrees; positions',
           'are apparent and in the mean ecliptic and equinox of date unless stated.',
           'Functions return `VV_OK` (0) or a negative status: `VV_INVALID` (-1),',
           '`VV_NO_EVENT` (-2) or `VV_UNDEFINED_HOUSES` (-3). Language packages',
           '(Python, JavaScript, Java/Kotlin, Dart) expose the same functions; see',
           '[bindings](../bindings).', '']
    tokens = re.split(r'(/\*.*?\*/)', body, flags=re.S)
    pending = ''
    for token in tokens:
        if token.startswith('/*'):
            comment = re.sub(r'^\s*\* ?', '', token[2:-2].strip(), flags=re.M).strip()
            heading = re.match(r'-+\s*(.*?)\s*-+$', comment)
            if heading:
                out += ['', f'## {heading.group(1)}', '']
                pending = ''
            else:
                pending = comment
            continue
        code = token.strip().replace('VV_API ', '')
        if not code:
            continue
        if pending:
            out += [pending.replace('\n', ' '), '']
            pending = ''
        out += ['```c', code, '```', '']
    (ROOT / 'docs').mkdir(exist_ok=True)
    (ROOT / 'docs' / 'API.md').write_text('\n'.join(out) + '\n')


if __name__ == '__main__':
    main()
