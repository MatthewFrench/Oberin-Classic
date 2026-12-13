Oberin native package notices
============================

LICENSE, ASSETS_LICENSE.md and TRADEMARKS.md are unmodified copies of the
repository policies. Individual third-party notices retain their own terms.
Preserve these notices with the corresponding source and binary distributions.

Included material
-----------------
- Pomme: its combined LICENSE.md, the complete LGPL 2.1 text, and the embedded
  minimp3 notice. Pomme's notice identifies MIT, LGPL, BSD, Boost and CC0 material.
  The complete CC0 text is also present in ThirdParty/Argon2/LICENSE.
- OpenPlay 2.2r5 includes Apple Public Source License 1.1 code. See the
  original notice, license and MODIFICATIONS.md in ThirdParty/OpenPlay.
  For source, choose your release at
  https://github.com/MatthewFrench/Oberin-Classic/releases
  and open OberinGame/lib/openplay in the corresponding source archive.
- Dear ImGui: LICENSE.txt and embedded notices from its three imstb headers.
- Argon2: LICENSE, including its CC0 and Apache 2.0 text.
- stb_image and stb_image_write: their embedded alternative-license comments.
- RSA MD5: the notice embedded in src/md5.h. The program contains code derived
  from the RSA Data Security, Inc. MD5 Message Digest Algorithm.
- SDL3: LICENSE.txt and the available hidapi and yuv2rgb license files.
- SDL3_ttf: LICENSE.txt.
- FreeType: LICENSE.TXT, FTL.TXT, GPLv2.TXT, dlg's LICENSE, BDF/PCF README
  notices, and embedded zlib, fthash and imported HarfBuzz notices. This program
  uses the FreeType project (https://freetype.org).
- TIFF: LICENSE.md.
- nlohmann-json: LICENSE.MIT.
- curl in Windows packages built with a static vcpkg triplet: the copyright
  file from the matching curl installation selected by the configured build.
- Fonts: the font README; full OFL texts for Dancing Script, Fira Mono,
  Tangerine and two Noto Sans JP files; the Noto OTF's extracted copyright
  notice; GUST/LPPL texts
  and the upstream README/manifest for TeX Gyre Chorus; and the extraction of
  Black Chancery's embedded public-domain statement. See
  ThirdParty/Fonts/README.md for font sources, versions and hashes.

Inventory scope
---------------
Notices come from this source tree and the dependency sources used by the
configured build. Embedded license comments are extracted verbatim; standalone
license files are copied byte-for-byte. This helper does not copy application
source, Git metadata, build caches, accounts or logs into the notice directory.

The inventory includes the named native dependencies and selected optional
upstream components. Catch2 is test-only and is not in the application bundle.
Platform-provided libraries and dynamically linked system libcurl are separate
from this inventory. Windows CI links curl statically and includes its notice
under ThirdParty/curl. Include matching notices for other bundled libraries.

LGPL text provenance
--------------------
LGPL-2.1.txt is an unmodified copy of the GNU Lesser General Public License,
version 2.1, obtained from the build environment's standard
/usr/share/common-licenses/LGPL-2.1 file. Its SHA-256 is:
20e50fe7aae3e56378ebf0417d9de904f55a0e61e4df315333e632a4d3555d95
