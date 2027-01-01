# SerialAgent Licensing

SerialAgent is a free and open-source derivative of the GPLv3 edition of Serial Studio,
licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`).
Full license text: [LICENSES/GPL-3.0-or-later.txt](LICENSES/GPL-3.0-or-later.txt).

Copyright notices from the upstream project are preserved:
Copyright © 2020–2026 Alex Spataru (<alex@serial-studio.com>) and upstream contributors,
with modifications Copyright © 2026–2027 SerialAgent contributors.

This document only routes you to the applicable license text; it adds no terms of its own.

## Pure GPLv3 software (no Pro modules, no extra terms)

SerialAgent builds with `GPL-3.0-or-later` and does **not** include, compile, or link any
proprietary Pro modules. The `BUILD_COMMERCIAL` build option and the commercial license
validation path have been removed from this project's CMake configuration; passing
`-DBUILD_COMMERCIAL=ON` is rejected at configure time.

For builds containing no Pro modules, `LICENSE.md` in the upstream project states that
you receive every right the GPL grants — use for any purpose, including commercial use;
private and distributed modification; and redistribution in source or binary form —
subject only to the GPL's own conditions.

## Source files in this repository

- Every first-party source file that is part of the SerialAgent build carries an SPDX
  expression granting `GPL-3.0-or-later` (or a GPL-compatible permissive license such as
  MIT/BSD/Apache-2.0), or is covered by [REUSE.toml](REUSE.toml) under those licenses.
- `scripts/license-boundary-check.py` verifies that every C/C++ file compiled into the
  build grants a GPLv3 license and that no `LicenseRef-SerialStudio-Commercial`-only file
  is compiled.
- Any leftover files in git history or uncompiled directories bearing the SPDX identifier
  `LicenseRef-SerialStudio-Commercial` **only** remain governed solely by that proprietary
  license, are not relicensed as GPL, and are excluded from SerialAgent builds and packages.

## Trademarks and third-party components

- Branding and trademarks: Serial Studio name and logo belong to their owner and are not
  granted by GPLv3. SerialAgent uses its own name and icon (`app/rcc/logo/serialagent.svg`,
  `app/deploy/macOS/SerialAgent.icns`). See `TRADEMARKS.md` for the upstream trademark policy.
- Third-party libraries and fonts keep their respective permissive/copyleft-compatible
  licenses, listed in [LICENSES/](LICENSES/) and [REUSE.toml](REUSE.toml).
