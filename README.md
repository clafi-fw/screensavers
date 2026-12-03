# ClaFi Screensavers

Twelve standalone Windows screen savers drawn by the ClaFi PathArt renderer. Each scene has its own project, icon and `.scr` file. Windows Screen Saver Settings lists `Mill.scr` as **ClaFi Mill** and uses the same naming pattern for all twelve scenes.

The pack includes Bot Talent, Chase, Clockwork, Comet, Earth, Ghost, High Wire, Jellyfish, Lighthouse, Mill, Orrery and Soft Hours.

## Run a screen saver

Right-click a scene’s `.scr` file and choose **Test** to play it, or **Install** to select it in Windows Screen Saver Settings. On Windows 11 these commands may appear under **Show more options**. Leave an installed file in its chosen location. Moving the mouse or pressing a key ends full-screen playback.

Choose **Settings** to open the scene’s ClaFi dialog. **OK** saves the choices for that screen saver. **Cancel** or **Esc** discards the edits.

| Page | Controls |
| --- | --- |
| Scene | Watch the live preview and adjust the options offered by the scene. Mill and Chase have themes, particles and lightning. Earth has globe styles and orbit gestures. High Wire has city themes, individual or split camera views, camera sway, drag and zoom. Choose **Follow her** beneath the camera cards to track the tightrope walker with the rooftop camera. It pans gradually and leaves more room on the side she faces, including when she steps backward. Releasing a drag eases the horizontal pan back over three seconds. After a drag, the camera keeps your chosen height while her whole figure fits and centers her vertically if she would be clipped. Comet can hide its foreground and Orrery can show orbital paths. |
| Performance | Choose CPU or GPU (Direct2D) playback, select a full-screen CPU render scale from 25% to 100%, and choose Unlimited, 15, 30 or 60 fps. |
| Information | Read the scene description, its cycle duration at normal speed, the ClaFi version and any scene credits. |

Full-screen playback defaults to CPU rendering at 50% scale and an unlimited frame rate. A previously saved full-resolution preference carries forward. GPU playback and the Windows preview render at their window size. If Direct2D presentation fails, playback continues using the CPU renderer.

## Build

Use Visual Studio 2026 with the **Desktop development with C++** workload, the v145 compiler, C++ standard library modules and a Windows SDK. The x64 build uses AVX2.

The pack uses [ClaFi 0.1.7](https://github.com/clafi-fw/cpp/releases/tag/ClaFi-v0.1.7) through the `Dependencies/ClaFi` submodule. Clone the pack with `--recurse-submodules`. From an existing checkout, fetch the pinned source with the following command.

```powershell
git submodule update --init
```

Open **ClaFi Screensavers.slnx**, select **Release | x64**, and build the solution. From a Visual Studio Developer PowerShell, the equivalent command is

```powershell
msbuild "ClaFi Screensavers.slnx" /p:Configuration=Release /p:Platform=x64
```

To build a single scene, pass its project file in place of the solution, for example `"High Wire/High Wire.vcxproj"`.

The solution compiles the pinned ClaFi source into a static library once. Each saver links its scene, the shared settings GUI and the renderer code it uses into its own executable. It uses the system graphics libraries for Direct2D and DirectComposition. Each project produces `dist/x64/Release/<scene>/<scene>.scr`. Each file can be distributed on its own.

The scenes and their icons come from ClaFi. The framework’s license is included in [ClaFi-LICENSE.txt](ClaFi-LICENSE.txt).
