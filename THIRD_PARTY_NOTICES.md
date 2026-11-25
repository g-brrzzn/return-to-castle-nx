# Third-party notices

The app (`return-to-castle-nx.nro`) is one statically linked executable. What is in it, and under which licence:

| Component | Where | Licence |
|---|---|---|
| Return to Castle Wolfenstein single player GPL source (id Software) | `SP/` | GPLv3 with id Software's additional terms ([SP/COPYING.txt](SP/COPYING.txt)) |
| iortcw | `SP/` | GPLv3 with the same additional terms |
| zlib 1.2.11 (with minizip's unzip) | `SP/code/zlib-1.2.11/` | zlib licence |
| libjpeg 8c | `SP/code/jpeg-8c/` | IJG licence |
| libogg 1.3.3, libvorbis 1.3.6 | `SP/code/libogg-1.3.3/`, `SP/code/libvorbis-1.3.6/` | BSD 3-clause |
| Opus 1.2.1, opusfile 0.9 | `SP/code/opus-1.2.1/`, `SP/code/opusfile-0.9/` | BSD 3-clause |
| SDL 2 (devkitPro's `switch-sdl2`) | linked from devkitPro portlibs | zlib licence |
| Mesa 20.1 (devkitPro's `switch-mesa`: nouveau, EGL, glapi) | linked from devkitPro portlibs | MIT |
| libdrm_nouveau (devkitPro's `switch-libdrm_nouveau`) | linked from devkitPro portlibs | MIT |
| libnx | linked from devkitPro | ISC |
| newlib and the GCC runtime (devkitA64) | linked by the toolchain | BSD-style and GPL with the runtime library exception |

Not linked (in the tree from iortcw, turned off for the Switch build): curl, FreeType, OpenAL, the rend2 renderer.

The game's data is not part of this project and is not distributed with it.

Two images use the game's artwork, to show which game the app runs: the README's header
([docs/images/header.png](docs/images/header.png), the game's logo) and the app's icon on the HOME menu
([nx/assets/icon.jpg](nx/assets/icon.jpg), the top of the game's cover). *Return to Castle Wolfenstein*, its logo
and its cover art belong to ZeniMax Media Inc.; they are not under this project's licence.
