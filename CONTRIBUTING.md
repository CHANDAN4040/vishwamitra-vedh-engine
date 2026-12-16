# Contributing

Thank you for helping. Because Vishwamitra Vedh is dual-licensed (AGPL and
commercial), every contribution must be offered under terms that let the
maintainer release it under both: by opening a pull request you confirm that
you wrote the change, and you license it to the project under the AGPL-3.0
or later and grant the maintainer the right to also license it under the
commercial licence.

Before a pull request:

- `cmake -S . -B build && cmake --build build && ctest --test-dir build`
- If you change `include/vishwamitra_vedh.h`, run `python3 tools/generate_bindings.py`,
  `python3 tools/generate_compat.py` and `python3 tools/generate_api_docs.py`
  and commit the generated files.
- Keep reference comparisons honest: add a case to `tests/` with its source.
