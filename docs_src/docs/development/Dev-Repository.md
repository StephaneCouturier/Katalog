# Source Repository

## Summary

This page documents the structure of the source repository of Katalog.

All Katalog variants are consolidated into a single repository, avoiding one repo per "major version":

- **Katalog 3** — QtQuick + KF6, the desktop application (from 3.0), see [Development Roadmap](Dev-Roadmap)
- **KatalogWeb** — REST API + web frontend (future, not started)

Katalog 2 (QtWidgets + KF6) was removed from the repository in 3.2 (issue #869). Its code is in the tag `v3.1`.

## Directory Structure

```
katalog/
├── CMakeLists.txt                 ← top-level orchestrator (thin)
├── README.md
├── LICENSE.md
├── CLAUDE.md
│
├── assets/                        ← logos, banners, icons, screenshots (project-level)
│
├── core/                          ← katalog-core (C++ static lib, UI-agnostic)
│   ├── CMakeLists.txt
│   ├── collection.cpp/h
│   ├── catalog.cpp/h
│   ├── database.cpp/h
│   ├── device.cpp/h
│   ├── search*.cpp/h
│   └── ...
│
├── docs/                          ← GitHub Pages static site (must stay at root)
│
├── docs_src/                      ← sources of Pages (using Docusaurus)
│
├── qt_quick/                      ← Katalog3 (QtQuick + KF6)
│   ├── CMakeLists.txt
│   ├── main.cpp
│   ├── appmanager.cpp/h           ← central QML context object
│   ├── adapters/                  ← QML-specific adapter classes
│   ├── Main.qml
│   ├── Page*.qml
│   ├── icons.qrc / images.qrc     ← resource files (icons, images)
│   ├── version.h.in               ← version header template
│   └── ...
│
├── web/                           ← KatalogWeb (future, undecided tech)
│   ├── server/                    ← REST API (C++ wrapping core, or separate tech)
│   │   ├── CMakeLists.txt         ← (if C++ approach)
│   │   └── main.cpp
│   └── frontend/                  ← Web UI
│       ├── package.json
│       └── src/
│
├── translations/                  ← shared .ts/.qm files
│   ├── CMakeLists.txt
│   └── Katalog_*.ts
│
├── packaging/                     ← packaging files
│   ├── linux/                     ← desktop entry, appdata, Flatpak manifest, local AppImage script
│   └── Theme.qml
│
├── external/                      ← third-party projects for integration study only
│   │                                 (not Katalog source; never built as part of Katalog)
│   ├── luckybackup/
│   └── VVV-1.5-src/
│
└── .github/workflows/             ← CI builds
    ├── Katalog_3_Build_linux_qt6_appimage.yml
    └── Katalog_3_Build_macOS.yml
```

## Root CMakeLists.txt Design

Thin orchestrator: `core` and `translations` are always built, and each application has its CMake option (simplified):

```cmake
cmake_minimum_required(VERSION 3.16)
project(Katalog LANGUAGES CXX)

# Core is always built
add_subdirectory(core)
add_subdirectory(translations)

# User interfaces
option(BUILD_QT_QUICK "Build Katalog3 - QtQuick/KF6 desktop" ON)
# option(BUILD_WEB_SERVER "Build KatalogWeb - REST API server" OFF)   # future

if(BUILD_QT_QUICK)
    add_subdirectory(qt_quick)
endif()
if(BUILD_WEB_SERVER)
    add_subdirectory(web/server)
endif()
```

Build commands:
```bash
cmake ..                          # Katalog3 (default)
cmake .. -DBUILD_WEB_SERVER=ON    # REST API (future)
```

## Key Design Decisions

1. **Translations are shared** — one pool of .ts files used by all variants. Translators see strings from all variants, but maintenance is simpler.

2. **Build one variant at a time** — not all variants every time. Each variant has its own CMakeLists.txt and links against `katalog-core`.

3. **Web approach undecided** — two options were considered:
   - **Option A**: C++ REST server wrapping `katalog-core` (e.g., QHttpServer). Single source of truth, no logic drift, but heavier deployment.
   - **Option B**: Separate backend (Python/Node/Go). Web-native tooling, but two implementations to maintain.
   - Decision deferred. The repo structure supports either approach.

4. **`core/` is fully UI-independent** — no Qt Widgets, Charts, or other UI headers. Stale `Qt6::Widgets`, `Qt6::Charts`, `KF6::XmlGui`, `KF6::Completion` links were removed from `katalog-core` during the migration.

5. **`external/` stays at root, never built** — contains third-party projects (`luckybackup`, `VVV-1.5-src`) used only for integration study. It is never part of the Katalog build and must not be moved into any variant directory.

6. **`docs/` stays at root** — required there for GitHub Pages. Its sources, including the specifications, are in `docs_src/`.

7. **File moves used `git mv`** — preserves per-file history. `git log --follow <file>` traces history across renames. GitHub's default log view does not follow renames automatically, but `git log --follow` and most IDE integrations do.

## Notes

- The `core/` library enforces strict UI independence: no QtWidgets headers, no QDialog, no QMessageBox, etc. Progress callbacks use `std::function<bool(int, int, QString)>`.
- **Each variant owns its version**, with its own `version.h.in` (Katalog 3: `qt_quick/version.h.in`). The root `CMakeLists.txt` has no `VERSION`. Each variant's `CMakeLists.txt` declares `project(... VERSION x.y)` and runs `configure_file()` on its template, writing `version.h` into its own build output directory. `core/CMakeLists.txt` has no version number — it is an internal static library with no published API version.
- The 30 supported languages and existing translation messages should not be disrupted during restructuring.
