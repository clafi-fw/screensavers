"""Plan, package and publish screensaver releases, or refresh the gallery."""

import argparse
import ctypes
from dataclasses import dataclass
from html import escape
import json
import os
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile


ROOT = Path(__file__).resolve().parents[2]
RELEASES = "https://github.com/clafi-fw/screensavers/releases"
THUMBNAIL_ALT = {
    "bot-talent": "A robot juggles colored balls beside a marionette on a red-curtained stage.",
    "chase": "A gray wolf runs after a tan hare along a trail beneath blue mountains.",
    "clockwork": "A brass pendulum hangs below interlocking gears, with a cobweb in the upper left corner.",
    "comet": "A bright comet leaves a golden trail above a dark mountain lake.",
    "earth": "City lights trace the night side of Earth below a satellite.",
    "ghost": "A white ghost floats above gravestones and a glowing pumpkin under a full moon.",
    "high-wire": "Grace walks along a wire above a moonlit avenue.",
    "jellyfish": "Pink and blue jellyfish float in shafts of light while a small blue one hovers by a spiral shell.",
    "lighthouse": "A red-and-white lighthouse shines from a rocky point above the moonlit sea.",
    "mill": "A windmill stands beside a pond, with a black-and-white cow across the water.",
    "orrery": "Planets and a belt of asteroids circle a glowing sun. A ringed planet sits at the lower left.",
    "soft-hours": "Melting clocks drape over a bare branch and a ledge, with sunlit cliffs in the distance.",
}


@dataclass(frozen=True)
class Scene:
    name: str
    description: str
    version: str
    prefix: str
    note: str = ""

    @property
    def slug(self):
        return self.prefix.removesuffix("-v")

    @property
    def tag(self):
        return self.prefix + self.version

    @property
    def archive(self):
        return f"{self.tag}-windows-x64.zip"

    @property
    def release_notes(self):
        return (f"The Windows x64 ZIP contains `{self.name}.scr` and the ClaFi license.\n\n"
                f"[{self.name} in the gallery](https://clafi-fw.github.io/screensavers/#{self.slug})")


def read_version(path):
    lines = path.read_text(encoding="utf-8-sig").splitlines()
    if len(lines) != 1 or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", lines[0]):
        raise ValueError(f"{path} must contain one line with major.minor.patch")
    return lines[0]


def scenes():
    solution = ET.parse(ROOT / "ClaFi Screensavers.slnx")
    result = []
    for project in solution.getroot().findall("Project"):
        folder = (ROOT / project.attrib["Path"]).parent
        resource = (folder / "Scene.rc").read_text(encoding="utf-8-sig")
        values = {
            key: re.sub(r"\\x([0-9a-fA-F]{4})", lambda match: chr(int(match[1], 16)), value)
            for key, value in re.findall(r'^#define SCENE_(\w+) L?"([^"]+)"', resource, re.MULTILINE)
        }
        scene = Scene(values["NAME"], values["DESCRIPTION"], read_version(folder / "version.txt"),
                      values["TAG_PREFIX"], values.get("NOTE", ""))
        if scene.name != folder.name or not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*-v", scene.prefix):
            raise ValueError(f"Invalid release metadata in {folder.name}/Scene.rc")
        result.append(scene)
    if len({s.prefix for s in result}) != len(result):
        raise ValueError("Each screensaver needs its own tag prefix")
    return result


def gallery(catalog):
    sizes = json.loads(Path(__file__).with_name("gallery-archive-sizes.json").read_text(encoding="utf-8"))
    cards = []
    for scene in catalog:
        image = f"images/{scene.slug}.jpg"
        preview = f"previews/{scene.slug}.mp4"
        for asset in (image, preview):
            if not (ROOT / "docs" / asset).is_file():
                raise FileNotFoundError(asset)
        name = escape(scene.name)
        size = f"{sizes[scene.archive] / 1_000_000:.2f} MB" if scene.archive in sizes else ""
        heading = f"<h3>{name}</h3>"
        if scene.slug in ("chase", "mill"):
            heading = (f'<div class="scene-heading">{heading} '
                       '<a href="#themes"><span data-i18n="withThemes">with themes</span><sup aria-hidden="true">*</sup></a></div>')
        elif scene.slug == "high-wire":
            heading = (f'<div class="scene-heading">{heading} '
                       '<a href="high-wire/"><span data-i18n="insideHighWire">Inside High Wire</span> <span aria-hidden="true">→</span></a></div>')
        description = f"{scene.description} {scene.note}" if scene.note else scene.description
        alt = escape(THUMBNAIL_ALT[scene.slug])
        cards.append(f'''        <article class="scene" id="{scene.slug}">
          <div class="scene-media" data-preview="{preview}">
            <img src="{image}" alt="{alt}" data-i18n-alt="alt.{scene.slug}" width="1280" height="720" loading="lazy">
          </div>
          {heading}
          <p data-i18n="scene.{scene.slug}">{escape(description)}</p>
          <div class="actions">
            <a class="download" href="{RELEASES}/download/{scene.tag}/{scene.archive}" aria-label="Download {name} for Windows x64" aria-describedby="{scene.slug}-size"><span data-i18n="downloadZip">Download ZIP</span> <span aria-hidden="true">↓</span></a>
            <small class="file-size" id="{scene.slug}-size">{size}</small>
            <a class="release" href="{RELEASES}/tag/{scene.tag}" aria-label="{name} release {scene.version}">v{scene.version}</a>
          </div>
        </article>''')
    index = ROOT / "docs/index.html"
    before, middle = index.read_text(encoding="utf-8").split("<!-- scenes -->")
    _, after = middle.split("<!-- /scenes -->")
    index.write_text(before + "<!-- scenes -->\n" + "\n".join(cards) + "\n<!-- /scenes -->" + after,
                     encoding="utf-8")


def package(scene):
    binary = ROOT / "dist/x64/Release" / (scene.name + ".scr")
    # Read the linked resources as data so a stale binary cannot get a new release tag.
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.LoadLibraryExW.argtypes = [ctypes.c_wchar_p, ctypes.c_void_p, ctypes.c_uint]
    kernel.LoadLibraryExW.restype = ctypes.c_void_p
    kernel.FreeLibrary.argtypes = [ctypes.c_void_p]
    load_string = ctypes.windll.user32.LoadStringW
    load_string.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_wchar_p, ctypes.c_int]
    module = kernel.LoadLibraryExW(str(binary), None, 2)
    if not module:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        for key, expected in ((3, scene.name), (6, scene.version), (7, scene.prefix)):
            text = ctypes.create_unicode_buffer(256)
            if not load_string(module, key, text, len(text)) or text.value != expected:
                raise ValueError(f"Rebuild {binary.name} before packaging {scene.tag}")
    finally:
        kernel.FreeLibrary(module)
    output = ROOT / "dist/releases" / scene.archive
    output.parent.mkdir(exist_ok=True)
    with ZipFile(output, "w", ZIP_DEFLATED, compresslevel=9) as archive:
        archive.write(binary, binary.name)
        archive.write(ROOT / "ClaFi-LICENSE.txt", "ClaFi-LICENSE.txt")
    print(output.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("gallery")
    plan = commands.add_parser("plan", help="List scenes whose version has no tag in this checkout")
    plan.add_argument("--all", action="store_true", help="Include tagged versions for a dry run")
    publish = commands.add_parser("publish")
    publish.add_argument("scenes", nargs="+", help="Scene names from the release plan")
    notes = commands.add_parser("notes")
    notes.add_argument("scene", help="Scene name")
    pack = commands.add_parser("package")
    pack.add_argument("scene", nargs="?", help="Scene name (default: all)")
    args = parser.parse_args()
    catalog = scenes()
    if args.command == "plan":
        tags = set(subprocess.check_output(["git", "tag", "--list"], cwd=ROOT, text=True).splitlines())
        print(json.dumps([scene.name for scene in catalog if args.all or scene.tag not in tags]))
    elif args.command == "publish":
        from github_release import list_releases, publish_archive

        by_name = {s.name: s for s in catalog}
        selected = [by_name[name] for name in args.scenes]
        repo = os.environ["GITHUB_REPOSITORY"]
        releases = list_releases(repo)
        for scene in selected:
            path = ROOT / "dist/releases" / scene.archive
            publish_archive(repo, releases, scene.tag, f"{scene.name} {scene.version}",
                            scene.release_notes, path, make_latest=False)
    elif args.command == "gallery":
        gallery(catalog)
    elif args.scene is None:
        for scene in catalog:
            package(scene)
    else:
        selected = next((scene for scene in catalog if scene.name == args.scene), None)
        if selected is None:
            parser.error(f"Unknown scene: {args.scene}")
        if args.command == "notes":
            print(selected.release_notes)
        else:
            package(selected)


if __name__ == "__main__":
    main()
