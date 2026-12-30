# PawnIO.Modules 0.2.12

TinyTray includes the unmodified signed `AMDFamily17.bin` module from the [upstream release](https://github.com/namazso/PawnIO.Modules/releases/tag/0.2.12) as a Win32 resource. Copyright © 2025 namazso and respective contributors. The module and its corresponding source are provided under [LGPL-2.1-or-later](COPYING).

- [Original source tree at the release revision](https://github.com/namazso/PawnIO.Modules/tree/40a95f0c812b09f78e05b2d5aa4614cbcef67b0a)
- [Module source](src/AMDFamily17.p) and [included headers](src/include)
- [Upstream build instructions and compiler](https://github.com/namazso/PawnIO.Modules/tree/40a95f0c812b09f78e05b2d5aa4614cbcef67b0a/_pawn)

The release module has SHA-256 `DAE74615761B78BDF064DFB3E136252DDCC6FC727D88F14738D0E5800D427A91`. Its source and includes are unchanged. The upstream build uses Pawn 4.1.7152 with the following command from the source directory.

```sh
pawncc AMDFamily17.p '-iinclude' '-C64' '-;+' '-(+' '-p'
```

Compilation and upstream signing are separate steps. The build of TinyTray verifies the distributed binary before embedding it. Neither the PawnIO driver nor its runtime DLL is distributed here. The optional sensor uses an existing system installation. This directory's license applies to the PawnIO component.
