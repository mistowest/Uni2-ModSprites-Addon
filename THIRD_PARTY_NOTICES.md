# Third-Party Notices

Uni2-ModSprites-Addon is licensed under the MIT License (see [LICENSE](LICENSE)).
The following third-party components are bundled as source code under `third_party/`.
No proprietary game code, game assets or prebuilt binaries are distributed in this repository.

## lodepng

- Location: `third_party/lodepng/`
- Version: LodePNG 20200306
- License: zlib License
- Copyright: Copyright (c) 2005-2020 Lode Vandevenne

```
This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

## Lua 5.4

- Location: `third_party/lua/`
- License: MIT License
- Copyright (C) 1994-2025 Lua.org, PUC-Rio

The full license text is in `third_party/lua/LICENSE`. Lua is compiled from source
into a static library and used only by the optional sandboxed automation feature
(`UNI2_SPRITE_ENABLE_LUA=ON`).

## Optional external components at build/run time

These are not bundled in this repository; their licenses apply to the corresponding
downloads or system packages:

| Component | Used by | License / source |
|---|---|---|
| GTK 3 | Linux desktop editor | LGPL-2.1+ (system package, dynamically linked) |
| UNI2-IM (UNI2-Improvement-Mod) | Host application for the native add-on (runtime, not bundled) | Upstream repository license; separate project at `https://github.com/Zanaylo/UNI2-Improvement-Mod` |
| linuxdeploy, AppImage tooling | Release AppImage build | MIT; downloaded by `packaging/build_appimage.sh` |

UNI2-IM itself is a separate project by its respective authors. This repository does not
bundle, patch or rebuild UNI2-IM; the native add-on in `src/addon/` targets the public
UNI2-IM add-on API v7 and is provided under this repository's MIT License. The release Mod
contains only the native add-on and Type B variation packages assembled from the user's
own legal game files, so it does not include any upstream UNI2-IM binaries or third-party
components.
