# ClaFi Screensavers

Twelve standalone Windows screen savers drawn by the ClaFi PathArt renderer. Each scene has its own project, icon and `.scr` file. Windows Screen Saver Settings lists `Mill.scr` as **ClaFi Mill** and uses the same naming pattern for all twelve scenes.

[Browse the screenshot gallery and download a scene](https://clafi-fw.github.io/screensavers/). Each screensaver has its own version, release notes and Windows x64 download.

[Download the complete Windows x64 pack](https://github.com/clafi-fw/screensavers/releases/latest/download/ClaFi-Screensavers-windows-x64.zip) to get all twelve `.scr` files in one **ClaFi Screensavers** folder. The [pack release notes](https://github.com/clafi-fw/screensavers/releases/latest) list each included version.

[Try the MillScene demo](https://github.com/clafi-fw/cpp/releases/tag/MillScene-v0.1.3) to explore all twelve scenes in one application. Windows and Linux downloads are available.

[![High Wire above a moonlit city avenue](docs/images/high-wire.jpg)](https://clafi-fw.github.io/screensavers/#high-wire)

The pack includes Bot Talent, Chase, Clockwork, Comet, Earth, Ghost, High Wire, Jellyfish, Lighthouse, Mill, Orrery and Soft Hours.

## Run a screen saver

Right-click a scene’s `.scr` file and choose **Test** to play it, or **Install** to select it in Windows Screen Saver Settings. On Windows 11 these commands may appear under **Show more options**. Leave an installed file in its chosen location. Moving the mouse or pressing a key ends full-screen playback.

Choose **Settings** to open the scene’s ClaFi dialog. **Preview** plays the scene full-screen with your current choices. Press a key or move the mouse to return to the dialog. **OK** saves the choices for that screen saver. **Cancel** or **Esc** discards the edits.

Each scene keeps its preferences in `%APPDATA%\ClaFi\<scene> screen saver\Settings.cfg`. Full-screen playback and the Windows preview read the same file. On first use, existing registry preferences carry forward and are written to the file when you press **OK**.

| Page | Controls |
| --- | --- |
| Scene | Watch the live preview and adjust the options offered by the scene. Mill and Chase have themes, particles and lightning. Earth has globe styles and orbit gestures. High Wire has city themes, individual or split camera views, camera sway, drag and zoom. Choose **Follow her** beneath the camera cards to track the tightrope walker with the rooftop camera. It pans gradually and leaves more room on the side she faces, including when she steps backward. Releasing a drag eases the horizontal pan back over three seconds. After a drag, the camera keeps your chosen height while her whole figure fits and centers her vertically if she would be clipped. Comet can hide its foreground and Orrery can show orbital paths. |
| Graphics | Choose CPU or GPU (Direct2D) playback, select a full-screen CPU render scale from 25% to 100%, and choose Unlimited, 15, 30, 60 or 120 fps. |
| Screens | The numbered rectangles follow the Windows display arrangement. Choose **Mirror** to play the same scene on every display, or click a rectangle or its **Show on display** option to play there and keep all other displays black. |
| Information | See the installed version, check for updates to this scene, or allow automatic checks at full-screen playback startup. The page also shows the scene’s repeat information, credits and settings folder. |

Full-screen playback defaults to CPU rendering at 50% scale and an unlimited frame rate. GPU playback and the Windows preview render at their window size. If Direct2D cannot create a render target, playback switches to the CPU renderer for that run.

Automatic checks are off by default. To allow them for a scene, select **Check automatically** on its Information page and press **OK**. At full-screen playback startup, ClaFi checks at most once every 24 hours, including failed or interrupted attempts. Opening Settings or either preview skips the automatic check. **Check for updates** runs a manual check at any time. When one is available, a small notice appears in the lower-right corner of the scene. Open **Settings → Information** for the download link. ClaFi keeps the update history in `PlaybackUpdate.cfg` beside the scene’s settings.

Each display has its own full-screen window. Mirror uses the primary display’s aspect ratio and adds black bars where needed. The settings preview and the Windows preview use the aspect ratio of the selected display, or the primary display in Mirror mode. If the selected display disconnects, playback stays black until it returns or you select another display. The screen map and playback update when Windows reports a display change. A debugger can observe the `WM_DEVICECHANGE` and `WM_DISPLAYCHANGE` messages in the debug output.

## Build

Use Visual Studio 2026 with the **Desktop development with C++** workload, the v145 compiler, C++ standard library modules and a Windows SDK. The x64 build uses AVX2.

The pack pins [ClaFi 0.1.7 with the automatic update fix](https://github.com/clafi-fw/cpp/commit/78eef5581871949f2d0b92b2c97afa1d1be0b409) through the `Dependencies/ClaFi` submodule. Clone the pack with `--recurse-submodules`. From an existing checkout, fetch the pinned source with the following command.

```powershell
git submodule update --init
```

Open **ClaFi Screensavers.slnx**, select **Release | x64**, and build the solution. From a Visual Studio Developer PowerShell, the equivalent command is

```powershell
msbuild "ClaFi Screensavers.slnx" /p:Configuration=Release /p:Platform=x64
```

To build a single scene, pass its project file in place of the solution, for example `"High Wire/High Wire.vcxproj"`.

The solution compiles the pinned ClaFi source into a static library once. Each saver links its scene, the shared settings GUI and the renderer code it uses into its own executable. It uses the system graphics libraries for Direct2D and DirectComposition. The Release build places all twelve `.scr` files together in `dist/x64/Release/`. Each file can be distributed on its own.

The scenes and their icons come from ClaFi. The framework’s license is included in [ClaFi-LICENSE.txt](ClaFi-LICENSE.txt).

## Release a scene

Set the scene’s `SCENE_VERSION` in its `Scene.rc` and keep its existing `SCENE_TAG_PREFIX`. Rebuild the scene in Release x64. With Python 3.9 or later, run `python tools/release.py package "High Wire"` (substitute the scene name) and `python tools/release.py gallery`. The packaging command checks the name, version and update prefix embedded in the binary before creating the ZIP in `dist/releases/`.

Commit the source and gallery. Create a GitHub release at that commit using the scene’s prefix followed by its version, for example `high-wire-v0.1.0`, and attach the generated ZIP with its original filename. GitHub Pages serves the gallery from `main/docs`.

The **Release screensaver pack** workflow assembles the latest stable release of each scene from its published ZIP. Whenever that set changes, it publishes the next `pack-v` patch release and marks it as the repository’s latest release. Upload component assets while the release is a draft, then publish it. A daily check picks up changes for which GitHub suppresses release events, including releases published with another workflow’s `GITHUB_TOKEN`. You can also run the workflow from the Actions tab. Re-running it with the same components keeps the current pack version.
