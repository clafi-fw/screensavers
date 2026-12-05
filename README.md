# ClaFi Screensavers

Twelve standalone Windows screen savers drawn by the ClaFi PathArt renderer. Each scene has its own project, icon and `.scr` file. Windows Screen Saver Settings lists `Mill.scr` as **ClaFi Mill** and uses the same naming pattern for all twelve scenes.

Each scene stores its settings under the publisher name in roaming app data, for example `ClaFi Screensavers/Mill` or `ClaFi Screensavers/High Wire`.

[Browse the screenshot gallery and download a scene](https://clafi-fw.github.io/screensavers/). Each screensaver has its own version, release notes and Windows x64 download.

[Download the complete Windows x64 pack](https://github.com/clafi-fw/screensavers/releases/latest/download/ClaFi-Screensavers-windows-x64.zip) to get all twelve `.scr` files in one **ClaFi Screensavers** folder. The [pack release notes](https://github.com/clafi-fw/screensavers/releases/latest) list each included version.

[Try the MillScene demo](https://github.com/clafi-fw/cpp/releases/tag/MillScene-v0.1.3) to explore all twelve scenes in one application. Windows and Linux downloads are available.

[![High Wire above a moonlit city avenue](docs/images/high-wire.jpg)](https://clafi-fw.github.io/screensavers/#high-wire)

The pack includes Bot Talent, Chase, Clockwork, Comet, Earth, Ghost, High Wire, Jellyfish, Lighthouse, Mill, Orrery and Soft Hours.

To follow one scene through the code, start with [Source/Mill/Scene.cpp](Source/Mill/Scene.cpp). It selects the Mill scene from ClaFi, whose drawing code lives in `Source/PathArt/Scenes/MillScene.cpp` in the [framework submodule](Dependencies/ClaFi). All twelve projects share the [Windows entry point](Source/Y-Shared/ScreenSaver.cpp).

## Build

Use Visual Studio 2026 with the **Desktop development with C++** workload, the v145 compiler, C++ standard library modules and a Windows SDK. The x64 build uses AVX2.

The [ClaFi submodule](Dependencies/ClaFi) pins the framework version used by the pack. Clone the pack with `--recurse-submodules`. From an existing checkout, fetch the pinned source with the following command.

```powershell
git submodule update --init
```

Open **ClaFi Screensavers.slnx**, select **Release | x64**, and build the solution. From a Visual Studio Developer PowerShell, the equivalent command is

```powershell
msbuild "ClaFi Screensavers.slnx" /p:Configuration=Release /p:Platform=x64
```

To build a single scene, pass its project file in place of the solution, for example `"Source/High Wire/High Wire.vcxproj"`.

The solution compiles the pinned ClaFi source into a static library once. Each saver links its scene, the shared settings GUI and the renderer code it uses into its own executable. It uses the system graphics libraries for Direct2D and DirectComposition. The Release build places all twelve `.scr` files together in `dist/x64/Release/`. Each file can be distributed on its own.

The scenes and their icons come from ClaFi. The framework’s license is included in [ClaFi-LICENSE.txt](ClaFi-LICENSE.txt).

## Update the ClaFi dependency

Enter a published framework version such as `0.1.8` on the single line in [ClaFi version.txt](ClaFi%20version.txt), then commit and push to `main`. GitHub Actions resolves the matching `ClaFi-v0.1.8` tag and commits its exact revision to `Dependencies/ClaFi`. Pull that commit with `git pull --recurse-submodules` to update your local checkout.

To release a screensaver with the new framework in the same push, also bump that scene’s `version.txt`. Its build and release tag will use the commit containing the refreshed pin. A framework-only change updates the dependency for future builds.

## Release a screensaver

Edit the scene’s `version.txt` to contain one line with the new `major.minor.patch` version, then commit and push to `main`. For example, edit `Source/High Wire/version.txt` to release High Wire. A single commit can bump several scenes.

GitHub Actions builds each scene whose version has no tag, embeds that version in the Windows x64 screensaver, and publishes the ZIP under the scene’s existing tag prefix (for example, `high-wire-v0.1.6`). Once the scene releases are published, Actions assembles the complete pack and publishes it as the latest release. To test the builds, run **Release screensavers** from the Actions tab with **dry_run** selected.
