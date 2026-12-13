# Oberin font assets

These fonts support native Classic Mac font mappings and readable Japanese/English
text. Third-party fonts retain their own terms; the game's code and asset licenses
do not replace them. Font files, hashes and upstream attribution are recorded below.

## Fonts

The bundle includes Fira Mono, TeX Gyre Chorus, Tangerine, Black Chancery, Dancing
Script and Noto Sans JP. The private preservation tree also retains Geneva.
Apple Chancery and Monaco are not bundled.

## Community source exports

A community source export omits `Geneva.ttf`. CMake selects
`OBERIN_COMMUNITY_FONTS` when that source file is absent. In this mode, Classic
font IDs 0, 1 and 3 use macOS's installed Geneva when available. On Windows,
Linux, and Macs without Geneva, they use the packaged `NotoSansJP-Regular.otf`.
The system font is read locally and is never copied into community packages.
Monospaced text can use system Monaco or a platform equivalent, with Fira Mono
included as a fallback. Script text uses system Apple Chancery where available
and has packaged script fallbacks. The readable Japanese option remains available.

Geneva and Noto Sans JP have different text metrics. Graphics and creator tests
cover the selected interface font and its layout. The original Geneva references
and private source font remain preserved separately. A private build containing
`Geneva.ttf` retains its existing font selection.

Community export, release preparation and shipping checks pin all seven packaged
font binaries and all eleven license/attribution files by SHA-256. Packages must
include the notices both alongside the fonts and under
`Legal/ThirdParty/Fonts/licenses`; missing, changed or unlisted font binaries
are rejected. The pinned inventory is in `tools/ci/shipping.py`.

The community export uses the verified upstream Tangerine Regular at
[Google Fonts revision `c2de15f7`](https://github.com/google/fonts/blob/c2de15f7863fcfa9500208336b08795613c867d5/ofl/tangerine/Tangerine-Regular.ttf),
with SHA-256
`3f5db6010de48f7173939f16621c0e0e794b589eec04e3b04e0a81be848dfab9`.
The private copy recorded below is retained unchanged.

## Upstream sources

The following files match the linked upstream distributions. Full licenses and attribution are retained under `licenses/`; preserve them in source and binary distributions. SHA-256 identifies each bundled file.

### Dancing Script

- `DancingScript-Regular.ttf`, version 2.001.
- [Exact upstream file](https://github.com/googlefonts/DancingScript/blob/291f87c05206179b6bfd53735a5638b5cc84e3b3/fonts/ttf/DancingScript-Regular.ttf).
- SIL OFL 1.1; copyright 2016 The Dancing Script Project Authors; reserved name
  `Dancing Script`.
- [Upstream license](https://github.com/googlefonts/DancingScript/blob/master/OFL.txt)
  copied unchanged to [DancingScript/OFL.txt](licenses/DancingScript/OFL.txt).
- SHA-256: `48ceb5145740383b3d21dbce5f3010bc456829d46ad92fc0df5fd7ce36c62371`.

### Fira Mono

- `FiraMono-Regular.ttf`, version 3.206.
- [Exact upstream file](https://github.com/google/fonts/blob/22d9fb782d20f88fc9952807408d0e56739cc43a/ofl/firamono/FiraMono-Regular.ttf).
- SIL OFL 1.1. [Mozilla's upstream license](https://github.com/mozilla/Fira/blob/master/LICENSE)
  is copied unchanged to [FiraMono/OFL.txt](licenses/FiraMono/OFL.txt), preserving the
  2012–2015 Mozilla Foundation and Telefonica attribution embedded in this version.
- SHA-256: `2e00b0cf3106a3d792f35711b7722740b76c02ee7300ea8c60f940584b7a8ac9`.

### Noto Sans JP OpenType

- `NotoSansJP-Regular.otf`, version 2.004 Japanese subset.
- [Exact upstream file](https://github.com/notofonts/noto-cjk/blob/165c01b46ea533872e002e0785ff17e44f6d97d8/Sans/SubsetOTF/JP/NotoSansJP-Regular.otf).
- SIL OFL 1.1. [Upstream license](https://github.com/notofonts/noto-cjk/blob/main/Sans/LICENSE)
  copied unchanged to [NotoSansJP/OFL.txt](licenses/NotoSansJP/OFL.txt).
- The upstream license has no copyright header. The font's embedded Adobe 2014–2021
  attribution is separately preserved in [COPYRIGHT.txt](licenses/NotoSansJP/COPYRIGHT.txt).
- SHA-256: `dff723ba59d57d136764a04b9b2d03205544f7cd785a711442d6d2d085ac5073`.

### Noto Sans JP variable TrueType

- `NotoSansJP-Variable.ttf`, version 2.004-H2; upstream filename `NotoSansJP[wght].ttf`.
- [Exact upstream file](https://github.com/google/fonts/blob/295d98a7a0c17c68f1341eaeea354e7960ea70d3/ofl/notosansjp/NotoSansJP%5Bwght%5D.ttf).
- SIL OFL 1.1; copyright Adobe 2014–2021; reserved name `Source`.
- [Upstream license](https://github.com/google/fonts/blob/main/ofl/notosansjp/OFL.txt)
  copied unchanged to [NotoSansJP-Variable/OFL.txt](licenses/NotoSansJP-Variable/OFL.txt).
- SHA-256: `c2f3b4d463500a2ddcd3849cded1fceeb9fd6d1c32e6cbecd568453ba50fc68f`.

### TeX Gyre Chorus

- `TeXGyreChorus-Regular.otf`, version 2.003; unchanged bytes from
  [texgyrechorus-mediumitalic.otf](https://tug.ctan.org/fonts/tex-gyre/opentype/texgyrechorus-mediumitalic.otf).
- GUST Font License, based on the LaTeX Project Public License 1.3c or later.
- Unchanged [GUST license](licenses/TeXGyreChorus/GUST-FONT-LICENSE.txt),
  [LPPL 1.3c](licenses/TeXGyreChorus/LPPL-1.3c.txt),
  [upstream README](licenses/TeXGyreChorus/README-TeX-Gyre-Chorus.txt), and
  [manifest](licenses/TeXGyreChorus/MANIFEST-TeX-Gyre-Chorus.txt) are included.
- Original notice sources: [CTAN documentation directory](https://tug.ctan.org/fonts/tex-gyre/doc/)
  and [LPPL 1.3c text](https://www.latex-project.org/lppl/lppl-1-3c.txt).
  The [complete original collection](https://ctan.org/texarchive/fonts/tex-gyre)
  remains available from CTAN. This directory bundles its OTF and the notices
  listed above.
- SHA-256: `b26e0f8edc4c56d881be73c871fb3fbeed045873f9a3202ccad967256d192e65`.

## Additional font provenance

### Black Chancery

`BlackChancery-Regular.ttf` embeds a public-domain statement naming Doug Miles and
Earl Allen. The exact text and its source are preserved in
[BlackChancery/NOTICE.txt](licenses/BlackChancery/NOTICE.txt). The notice is extracted
from the bundled binary; it is not an OFL notice.

SHA-256: `532c89b9841cfbced0f4337863d6b062f4e8b92902f73d369bd302a2b39234d2`.

### Tangerine

The private preservation copy of `Tangerine-Regular.ttf` identifies Tangerine Regular, version 1.3,
with a 2010 copyright attribution to Toshi Omagari. This matches the family,
style and copyright in the
[Google Fonts metadata](https://github.com/google/fonts/blob/c2de15f7863fcfa9500208336b08795613c867d5/ofl/tangerine/METADATA.pb).

The complete [upstream SIL OFL 1.1 notice](https://github.com/google/fonts/blob/c2de15f7863fcfa9500208336b08795613c867d5/ofl/tangerine/OFL.txt),
including the Toshi Omagari attribution, is copied unchanged to
[Tangerine/OFL.txt](licenses/Tangerine/OFL.txt) and included in native packages.
The notice's SHA-256 is
`adadb8d5d34fe2218dca0f4a4919a9b6f81dfaebb289e5446ac7b3063d6965e9`.

The private copy has not been matched byte for byte to an authoritative
download. All 231 glyph payloads match the Google Fonts version 1.3 file after
trailing zero padding is ignored. The horizontal metrics tables also match,
but other tables differ. The
[upstream font at the recorded revision](https://github.com/google/fonts/blob/c2de15f7863fcfa9500208336b08795613c867d5/ofl/tangerine/Tangerine-Regular.ttf)
has SHA-256
`3f5db6010de48f7173939f16621c0e0e794b589eec04e3b04e0a81be848dfab9`.
Including its notice preserves the corresponding upstream terms and
attribution. It does not establish the origin of the differences in the
private file or clear them for distribution. Its bytes are unchanged.

Private-copy SHA-256: `05aba5b1e063f152949f98223fcc7c98f23c910bd05acb869dcea6222781f676`.

### Geneva in the private preservation tree

The existing provenance record identifies `Geneva.ttf` as copied from
`/System/Library/Fonts/Geneva.ttf` on macOS. Its metadata names Apple, Type Solutions,
and The Font Bureau and identifies version 17.0d2e1. This records the source and
metadata of the bundled file.

The community source export excludes this file. This provenance record does
not establish permission to redistribute it.

SHA-256: `b33d76749bbe41ebdffbdfc0330ace133f231d845539063bb2499d6681681a2a`.

## Redistribution

Keep these notices and the accompanying license files with the fonts. Preserve attribution and applicable reserved-name terms when modifying fonts.
