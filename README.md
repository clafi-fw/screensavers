# MillScene Screensavers

Twelve standalone Windows screen savers drawn by the ClaFi PathArt renderer. Each scene has its own project, icon and `.scr` file.

The pack includes Bot Talent, Chase, Clockwork, Comet, Earth, Ghost, High Wire, Jellyfish, Lighthouse, Mill, Orrery and Soft Hours.

## Run a screen saver

Right-click a scene’s `.scr` file and choose **Test** to play it, or **Install** to select it in Windows Screen Saver Settings. On Windows 11 these commands may appear under **Show more options**. Leave an installed file in its chosen location. Moving the mouse or pressing a key ends full-screen playback.

**Settings** saves the render resolution separately for each scene. Full-screen playback defaults to half the display width and height. Select **Render at full resolution** for finer detail. The small preview always renders at its own size.

## Build

Use Visual Studio 2026 with the **Desktop development with C++** workload, the v145 compiler, C++ standard library modules and a Windows SDK. The x64 build uses AVX2.

The pack uses [ClaFi 0.1.0](https://github.com/clafi-fw/cpp/releases/tag/ClaFi-v0.1.0) through the `Dependencies/ClaFi` submodule. Clone the pack with `--recurse-submodules`. From an existing checkout, fetch the pinned source with the following command.

```powershell
git submodule update --init
```

Open **MillScene Screensavers.slnx**, select **Release | x64**, and build the solution. From a Visual Studio Developer PowerShell, the equivalent command is

```powershell
msbuild "MillScene Screensavers.slnx" /p:Configuration=Release /p:Platform=x64
```

To build a single scene, pass its project file in place of the solution, for example `"High Wire/High Wire.vcxproj"`.

The solution compiles ClaFi into a static library once. Each project links its own scene and produces `dist/x64/Release/<scene>/<scene>.scr`. Each file can be distributed on its own.

The scenes and their icons come from ClaFi. The framework’s license is included in [ClaFi-LICENSE.txt](ClaFi-LICENSE.txt).
