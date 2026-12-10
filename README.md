# ClaFi Screensavers

Twelve animated 64-bit Windows screensavers built with [ClaFi](https://github.com/clafi-fw/cpp), a C++20 modules UI framework.

**[Browse & Download on the Website →](https://screensavers.clafi.dev/)**

---

## Preview & Benchmark with MillScene

Check out all 12 scenes in one place using **[MillScene](https://screensavers.clafi.dev/)** (Windows/Linux), which features live theme/camera switching and a performance overlay tracking resolution, backend (`CPU`/`GPU`), frame times, and live FPS.

---

## The Collection

| | | |
| :---: | :---: | :---: |
| ![Bot Talent](docs/images/bot-talent.jpg)<br>**Bot Talent** | ![Chase](docs/images/chase.jpg)<br>**Chase** *(themes & weather)* | ![Clockwork](docs/images/clockwork.jpg)<br>**Clockwork** |
| ![Comet](docs/images/comet.jpg)<br>**Comet** | ![Earth](docs/images/earth.jpg)<br>**Earth** *(interactive orbit)* | ![Ghost](docs/images/ghost.jpg)<br>**Ghost** |
| ![High Wire](docs/images/high-wire.jpg)<br>**High Wire** *(themes)* | ![Jellyfish](docs/images/jellyfish.jpg)<br>**Jellyfish** | ![Lighthouse](docs/images/lighthouse.jpg)<br>**Lighthouse** |
| ![Mill](docs/images/mill.jpg)<br>**Mill** *(themes & weather)* | ![Orrery](docs/images/orrery.jpg)<br>**Orrery** | ![Soft Hours](docs/images/soft-hours.jpg)<br>**Soft Hours** |

---

## Installation & Requirements

1. **Download & Extract:** Grab the pack or individual `.scr` files from [GitHub Releases](../../releases) and extract them.
2. **Install:** Right-click any `.scr` file to **Test** or **Install** via Windows Screen Saver Settings (on Windows 11, check *Show more options*). *Note: Unsigned binaries may trigger a Windows SmartScreen prompt; click **More info → Run anyway** if downloaded from official releases.*
3. **Requirements:** 64-bit Windows (10/11) and an x86-64 processor with **AVX2** support.

---

## Sources & License

* **Structure:** Wrapper files and GitHub workflows reside here, while the core rendering logic lives in the [ClaFi framework](https://github.com/clafi-fw/cpp) under `Showcase/PathArt/Scenes`.
* **License:** Open source under the [zlib license](ClaFi-LICENSE.txt).
