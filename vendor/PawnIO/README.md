# PawnIO.Modules 0.2.12

TinyTray includes the unmodified signed `AMDFamily17.bin` and `LpcIO.bin` modules from the [upstream release](https://github.com/namazso/PawnIO.Modules/releases/tag/0.2.12) as Win32 resources. Copyright © 2023, 2025 namazso and respective contributors. The modules and their corresponding sources are provided under [LGPL-2.1-or-later](COPYING).

- [Original source tree at the release revision](https://github.com/namazso/PawnIO.Modules/tree/40a95f0c812b09f78e05b2d5aa4614cbcef67b0a)
- [Ryzen module](src/AMDFamily17.p), [LPC module](src/LpcIO.p) and [included headers](src/include)
- [Upstream build instructions and compiler](https://github.com/namazso/PawnIO.Modules/tree/40a95f0c812b09f78e05b2d5aa4614cbcef67b0a/_pawn)

| Module | Release SHA-256 |
| --- | --- |
| `AMDFamily17.bin` | `DAE74615761B78BDF064DFB3E136252DDCC6FC727D88F14738D0E5800D427A91` |
| `LpcIO.bin` | `B3896A1CAB0D808FCA31FE2EBCAE045D59DAC690DA87B17C858BB8DA357EB45E` |

The sources and includes are unchanged. The upstream build uses Pawn 4.1.7152 with the following commands from the source directory.

```sh
pawncc AMDFamily17.p '-iinclude' '-C64' '-;+' '-(+' '-p'
pawncc LpcIO.p '-iinclude' '-C64' '-;+' '-(+' '-p'
```

Compilation and upstream signing are separate steps. The build of TinyTray verifies both distributed binaries before embedding them. Neither the PawnIO driver nor its runtime DLL is distributed here. The optional hardware support uses an existing system installation. This directory's license applies to the PawnIO component.
