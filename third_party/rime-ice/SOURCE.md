# rime-ice dictionary source

- Upstream: https://github.com/iDvel/rime-ice
- Pinned commit: `3a543652a42c21904c62bd881d65e987600f0722`
- Input files: `cn_dicts/base.dict.yaml` and `cn_dicts/8105.dict.yaml`
- License: GPL-3.0-only (see `LICENSE` in this directory)

`assets/pinyin_open_source.tsv` is a deterministic compact derivative containing the 100,000 highest-frequency base entries plus the full 8105-character table. Rebuild it with `tools/build_rime_ice_dictionary.py` from the pinned upstream files.
