"""Publish a pack from the stable component releases. Run by the pack workflow."""

import hashlib
import io
import json
import os
from pathlib import Path
import re
import tempfile
from urllib.request import urlopen
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from github_release import api, list_releases, publish_archive
from release import scenes


PACK_FILE = "ClaFi-Screensavers-windows-x64.zip"
PACK_PREFIX = "pack-v"
GALLERY = "https://clafi-fw.github.io/screensavers/"
DEMO = "https://github.com/clafi-fw/cpp/releases/tag/MillScene-v0.1.3"


def version(tag, prefix):
    if tag.startswith(prefix) and re.fullmatch(r"\d+\.\d+\.\d+", tag[len(prefix):]):
        return tuple(map(int, tag[len(prefix):].split(".")))
    return ()


def latest(releases, prefix):
    candidates = (r for r in releases if not r["draft"] and not r["prerelease"]
                  and version(r["tag_name"], prefix))
    return max(candidates, key=lambda r: version(r["tag_name"], prefix), default=None)


def components(catalog, releases):
    selected = []
    for scene in catalog:
        release = latest(releases, scene.prefix)
        if release is None:
            raise ValueError(f"No stable release for {scene.name}")
        tag = release["tag_name"]
        filename = f"{tag}-windows-x64.zip"
        asset = next((a for a in release["assets"] if a["name"] == filename), None)
        if not asset or not re.fullmatch(r"sha256:[0-9a-f]{64}", asset.get("digest") or ""):
            raise ValueError(f"{tag} needs a published {filename} with a SHA-256 digest")
        selected.append((scene, release, asset))
    return selected


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def input_marker(selected):
    inputs = [(scene.name, release["tag_name"], asset["digest"]) for scene, release, asset in selected]
    return "<!-- pack-inputs " + sha256(json.dumps(inputs).encode()) + " -->"


def add_file(pack, name, data):
    # A fixed timestamp keeps retries with the same files reproducible.
    entry = ZipInfo(f"ClaFi Screensavers/{name}")
    entry.external_attr = 0o100644 << 16
    pack.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)


def build_pack(path, selected):
    licenses = []
    with ZipFile(path, "w") as pack:
        for scene, release, asset in selected:
            with urlopen(asset["browser_download_url"], timeout=90) as response:
                data = response.read()
            if "sha256:" + sha256(data) != asset["digest"]:
                raise ValueError(f"Download digest mismatch for {release['tag_name']}")
            with ZipFile(io.BytesIO(data)) as archive:
                name = scene.name + ".scr"
                add_file(pack, name, archive.read(name))
                notice = archive.read("ClaFi-LICENSE.txt")
                if notice not in licenses:
                    licenses.append(notice)
        add_file(pack, "ClaFi-LICENSE.txt", b"\n\n".join(licenses))


def publish():
    repo = os.environ["GITHUB_REPOSITORY"]
    endpoint = f"repos/{repo}/releases"
    releases = list_releases(repo)
    catalog = scenes()
    selected = components(catalog, releases)
    previous = latest(releases, PACK_PREFIX)
    marker = input_marker(selected)
    if (previous and marker in (previous["body"] or "")
            and any(a["name"] == PACK_FILE and a["state"] == "uploaded" for a in previous["assets"])):
        if api(endpoint + "/latest")["id"] != previous["id"]:
            api(f"{endpoint}/{previous['id']}", "PATCH", {"make_latest": "true"})
        print(f"{previous['tag_name']} already contains these component releases.")
        return

    # Standalone releases join the next pack, but do not trigger one on their own.
    if previous and os.environ.get("GITHUB_EVENT_NAME") != "workflow_dispatch":
        standalone = Path(__file__).with_name("standalone.txt").read_text(encoding="utf-8").splitlines()
        if any(release["tag_name"] in standalone for _, release, _ in selected):
            others = [release for release in releases if release["tag_name"] not in standalone]
            if input_marker(components(catalog, others)) in (previous["body"] or ""):
                print(f"Only standalone releases changed since {previous['tag_name']}.")
                return

    major, minor, patch = version(previous["tag_name"], PACK_PREFIX) if previous else (0, 1, -1)
    number = f"{major}.{minor}.{patch + 1}"
    tag = PACK_PREFIX + number
    title = f"ClaFi Screensavers {number}"
    notes = []
    for scene, release, _ in selected:
        scene_version = release["tag_name"][len(scene.prefix):]
        notes.append(f"- [{scene.name} {scene_version}]({release['html_url']})")
    body = ("Download the Windows x64 ZIP and extract it where you want to keep your screensavers. "
            "All the `.scr` files are together in the **ClaFi Screensavers** folder.\n\n"
            f"[Browse the screenshot gallery]({GALLERY}) · [Try all the scenes in MillScene]({DEMO})\n\n"
            "## Included screensavers\n\n" + "\n".join(notes) + "\n\n" + marker)
    with tempfile.TemporaryDirectory() as work:
        path = Path(work) / PACK_FILE
        build_pack(path, selected)
        publish_archive(repo, releases, tag, title, body, path, make_latest=True)


if __name__ == "__main__":
    publish()
