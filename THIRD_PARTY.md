# Third-party notices and distribution gate

SFML 3.1.0, zlib/png license: see licenses/SFML.md.
Roboto Mono, Copyright 2015 The Roboto Mono Project Authors, SIL OFL 1.1:
see static/fonts/roboto_mono/LICENSE.txt.
Icons shipped in original prototype are attributed to Icons8 by its README:
https://icons8.com/ . Exact source URLs, license tier and redistribution rights
have NOT been verified. Public distribution remains blocked pending this evidence
or replacement assets with known rights.

SFML source fetches pinned third-party text libraries. Their notices are copied
into candidate archives by the packaging workflow. Linux dependency licenses must
be audited against the actual final bundled library inventory before promotion.

Vendored static dependency notices from the pinned SFML fetch: FreeType under the
FreeType License (licenses/FreeType-FTL.txt), HarfBuzz (licenses/HarfBuzz-COPYING),
SheenBidi Apache 2.0 (licenses/SheenBidi-LICENSE), stb_image and stb_image_write
under their MIT option (licenses/stb-image-LICENSE.txt). These notices are packaged
in the APK under assets/licenses as well as desktop bundles. libc++ runtime uses
the LLVM Apache 2.0 with LLVM exceptions license (licenses/libcxx-LICENSE.txt).
