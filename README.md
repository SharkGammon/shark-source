# SHARK 1.0 - source code

SHARK is a backgammon program for Windows, a modified version of GNU Backgammon 1.08.003.
Downloads and information: https://sharkgammon.com

This repository holds the complete corresponding source of the SHARK 1.0 release,
under the GNU General Public License, version 3 or (at your option) any later version.
The full licence text is in `COPYING`. SHARK has NO WARRANTY.

## What is here

| Folder / file | Content |
|---|---|
| `gnubg/` | The program source (GNU Backgammon with the SHARK changes). Includes the `util.c` change that makes the program find its data folder next to the exe (`<exe folder>\..\share\gnubg`) so it runs from any folder. |
| `bots/`, `shark_bite.ini` | The computer-player personality files read by the program. |
| `help_src/` | Source of the built-in Help (HTML, six languages). |
| `release/Shark.iss` | Inno Setup script that builds the installer. |
| `release/scripts/` | `make-package.ps1` (builds the portable folder and zip), `test-headless.ps1`, and the two text files placed in the package root. |
| `docs/pgo_build_2026-12.txt` | Exact commands of the profile-guided (PGO) release build. |
| `docs/package/` | `COPYING`, `SHARK-NOTICE.txt` (what was changed from GNU Backgammon) and `THIRD-PARTY-NOTICES.txt` (libraries shipped in the package). |

## Building (Windows, MSYS2 UCRT64)

```
./autogen.sh
./configure --prefix=/c/TavlaProjesi/install --without-python --with-gtk3 --without-board3d
make -j12 && make install
```

Run these in `gnubg/`. The release exe was built with PGO; see `docs/pgo_build_2026-12.txt`. Files changed after the profile was recorded (the board point-number change) were compiled without profile data.
`release/scripts/make-package.ps1` then assembles the package folder from the installed files
(adjust the paths at the top of the script to your own folders).

## What is not covered by the GPL

The name "SHARK", the logo, the bot portraits (`gnubg/bot_portraits`, `gnubg/start_bg.png`) and the
other artwork are not covered by the GPL; all rights reserved. They are included only so that the program
can be built and run as released. Everything else is free software.

## Contact

General: info@sharkgammon.com. Bug reports and technical problems: support@sharkgammon.com

