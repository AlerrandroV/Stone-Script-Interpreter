# GNU Unifont (subset)

The window runtime draws text with a subset of GNU Unifont 18.0.02,
generated into `src/font_data.inc` by `tools/gen_font.py`.

Copyright (C) 1998-2026 Roman Czyborra, Paul Hardy, Qianqian Fang, Andrew
Miller, Johnnie Weaver, David Corbett, Ælla Chiana Moskopp, Rebecca
Bettencourt, Minseo Lee, Ho-Seok Ee, et al.

Unifont is dual-licensed under the GNU GPL version 2 or later with the GNU
font embedding exception, and under the SIL Open Font License version 1.1.
mindstone uses it under the **SIL Open Font License 1.1**, whose text is in
[`OFL-1.1.txt`](OFL-1.1.txt). No Reserved Font Name is declared.

Changes from the original: only some Unicode blocks are kept (see
`RANGES` in `tools/gen_font.py`), and 16-pixel-wide glyphs are narrowed to
8 pixels by merging each pair of columns.

Source: https://ftp.gnu.org/gnu/unifont/unifont-18.0.02/ (home page:
https://unifoundry.com/unifont/).
