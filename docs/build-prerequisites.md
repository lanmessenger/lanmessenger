---
title: Build prerequisites
description: OpenSSL setup, CMake configure and build, translations, audio playback and system tray support.
---

Covers the platform-independent part of the build. For the rest, see
[Building on Windows](build-windows.md), [Building on Linux](build-linux.md)
and [Building on macOS](build-macos.md).

## Compiling/installing OpenSSL

If a precompiled binary distribution of OpenSSL is available for your
platform, you can use it instead of building from source.

The steps for compiling OpenSSL vary depending on your platform.
The package that you get from the OpenSSL website gives detailed
instructions on how to compile on all supported platforms. OpenSSL itself
may need additional software packages to compile depending on your system.

Make sure that OpenSSL is built as a shared library.

### Windows

Get a prebuilt 64-bit OpenSSL 3.x distribution. The CI build installs
it with vcpkg:

```bash
vcpkg install openssl:x64-windows
```

The Win64 OpenSSL 3.x package from
http://www.slproweb.com/products/Win32OpenSSL.html works too. While
installing it, make sure that the option to copy DLLs to the OpenSSL
binaries directory is selected in the Additional Tasks page.

Whatever source you use, lay the files out in a folder called `openssl`
which should be at the same level as the folder `lmc`:

```text
openssl
 |-bin      (libcrypto-*.dll, libssl-*.dll)
 |-include  (openssl headers)
 |-lib      (libcrypto.lib, libssl.lib)
```

The build step copies the runtime DLLs from `openssl\bin` to the output
folder.

### Linux/X11

Many Linux distributions come with pre-compiled OpenSSL packages. If your
system has one, you may be able to link the project to it. If your system
lacks the package, or if you are unable to link with it, you need to build
OpenSSL from source.

Specify the `shared` switch to ensure that OpenSSL is built as a shared
library.

The CI build simply points the `openssl` folder at the system OpenSSL:

```bash
mkdir openssl
ln -sfn /usr/include openssl/include
ln -sfn /usr/lib/x86_64-linux-gnu openssl/lib
```

### macOS

macOS does not ship a linkable OpenSSL. The CI build installs it with
Homebrew:

```bash
brew install openssl@3
```

and points the `openssl` folder at the Homebrew prefix:

```bash
mkdir openssl
ln -sfn "$(brew --prefix openssl@3)/include" openssl/include
ln -sfn "$(brew --prefix openssl@3)/lib" openssl/lib
```

## Configuring and building

Configure and build from the repository root:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target package-local --parallel
```

The `package-local` target stages the runtime bundle (the
application binary, translations, the resource bundle, sounds) into the
`LMC_RELEASE_DIR`
directory, which defaults to `<build-dir>/release`. The packaging scripts
under `setup` expect the layout in `release`, so pass
`-DLMC_RELEASE_DIR="$PWD/release"` when you plan to build the
install packages (this is what the CI build does).

History storage runs on SQLite via the Qt Sql driver (QSQLITE; the Qt Sql
development files ship with `qt6-base-dev`). Linux runtime needs the
distro driver (Debian/Ubuntu: `libqt6sql6-sqlite`, see `setup/linux/nfpm.yaml`;
system packages do not bundle the plugin). On Windows/macOS the deploy
tools (`windeployqt` / `macdeployqt`) stage the driver because lmc links
`Qt6::Sql` — see [Building on Windows](build-windows.md).

If OpenSSL is laid out in the `openssl` folder described above, pass
`-DOPENSSL_ROOT_DIR=$PWD/openssl` to the configure command. Otherwise the
system OpenSSL found by CMake is used.

## Translations

The build also bundles Qt's own translations (`qtbase_*.qm`: the strings
of the standard dialogs) into `lang/system` next to the app's
translations. They are taken from the Qt used for the build, so the Qt
translations must be present on the build machine: the
`qt6-translations-l10n` package on Debian/Ubuntu, the translations
component of the Qt installer on Windows/macOS. Configuration fails if
none are found (override the lookup with
`-DLMC_QT_TRANSLATIONS_DIR=<abs path>` if needed). With the reference Qt
versions (6.4/6.8.3) there are no Qt translations for `el_GR`, `ml_IN`,
`ro_RO`, `sl_SI` and `sv_SE`, so those locales keep English standard
dialogs (for `sl_SI` this drops the previously vendored file - accepted).

The application's own translation sources live in `translations/` and are
named `lmc_<locale>.ts` (Qt Linguist format); the build picks the
directory up automatically (`file(GLOB CONFIGURE_DEPENDS)`), so adding a
translation is just dropping a file there - the compiled `.qm` keeps the
locale name (`ru_RU.qm`) in `lang/` next to `system/`. With the Visual
Studio generator, re-run configure after adding or removing a file.

## Audio playback support

LAN Messenger can play sounds to accompany certain events. This behaviour
is customizable in the Preferences dialog. Sounds are played through the
Qt Multimedia module (`QSoundEffect`), so that module must be available at
build and run time. On Linux install the Qt Multimedia development and
runtime packages (`qt6-multimedia-dev`, `libqt6multimedia6`). If no audio
output device is available, the sound options will be grayed out in the
Preferences dialog.

## SVG icon support

The icon packs (`papirus`, `papirus-color`, `fluent`, `wincolor`) ship SVG artwork, rendered
through the QtSvg image plugin (`qsvg`) — not through a linked Qt module
(`src/CMakeLists.txt` links no `Qt6::Svg`), so the deploy/packaging tools
do not pick it up on their own. Without the plugin the icons silently
fall back through fluent to the bundled PNGs (`legacy` is PNG-only and needs no plugin).

- Linux: build with `qt6-svg-dev` (`libqt6svg6-dev` on 22.04), ship the runtime `libqt6svg6`
  (see `setup/linux/nfpm.yaml`; the 24.04 `t64` rename is covered by the
  `libqt6svg6t64 | libqt6svg6` alternative).
- Windows: install the `qtsvg` Qt module and run
  `windeployqt --release --svg` (see [Building on Windows](build-windows.md)).
- macOS: install the `qtsvg` Qt module; `stage-mac-app` copies the plugin
  and `QtSvg.framework` by hand (`macdeployqt` skips them without a
  linked `QtSvg`), then asserts the plugin is in the bundle.

## System tray support

On desktops that do not have a system tray, the system tray options will
be grayed out in the Preferences dialog.
