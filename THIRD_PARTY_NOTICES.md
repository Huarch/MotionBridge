# Third-party notices

This repository and release package do not include game assets, game-side
Mods, F8Studio binaries, firmware, or device drivers.

## osr-emu

The Motion Bridge SR6 preview includes converted model geometry derived from
[osr-emu](https://github.com/ayvajs/osr-emu), version 0.7.0. osr-emu is
licensed under the MIT License, Copyright (c) 2021 ayvajs. A copy of its
license is included beside the packaged model assets.

## MultiFunPlayer

Motion Bridge's fixed-cadence output and cross-axis smart-limit designs were informed by
[MultiFunPlayer](https://github.com/Yoooi0/MultiFunPlayer), which is licensed
under the MIT License, Copyright (c) 2020 Yoooi. Motion Bridge uses its own
C++/Qt implementation for the live game-stream pipeline.

## Fluent System Icons

The workbench navigation and action icons include SVG artwork from
[Microsoft Fluent System Icons](https://github.com/microsoft/fluentui-system-icons).
Copyright (c) 2020 Microsoft Corporation. Licensed under the MIT License.
The original SVG files and license are in `assets/icons/fluent/`; the license
is also embedded in the application resources. Theme coloring is applied at runtime.

## Qt runtime

Portable builds dynamically link Qt 6.8.3, including Qt Quick, Qt Quick Controls,
Qt Quick 3D, Qt SVG, Qt Network, Qt Serial Port and Qt WebSockets. Qt is copyright
The Qt Company Ltd. and other contributors and is available under its applicable
LGPL/GPL/commercial licenses. LGPL license texts are included in the portable
runtime's `docs` directory. Corresponding Qt source is available from the official
Qt 6.8.3 source archive at `https://download.qt.io/archive/qt/6.8/6.8.3/single/`.
The Windows portable launcher extracts the dynamically linked runtime into
`cache/runtime`; these DLLs can be replaced with compatible builds.
Use `MotionBridge.exe --extract-runtime` to prepare the cache without starting
the application. Instructions and license notices remain accessible in the cache.

## Game and device names

Game, hardware, and product names belong to their respective owners. Their
names are used only to describe compatibility. This is an unofficial community
project and is not endorsed by game developers or device vendors.
