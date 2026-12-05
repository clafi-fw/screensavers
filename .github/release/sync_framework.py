"""Resolve the selected ClaFi release and record its commit in the submodule pin."""

import os
from pathlib import Path
import subprocess

from github_release import api
from release import read_version


VERSION_FILE = Path("ClaFi version.txt")
SUBMODULE = "Dependencies/ClaFi"
FRAMEWORK = "clafi-fw/cpp"


def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()


def release_commit(tag):
    release = api(f"repos/{FRAMEWORK}/releases/tags/{tag}")
    if release["draft"] or release["prerelease"] or release["tag_name"] != tag:
        raise ValueError(f"{tag} must be a published stable ClaFi release")
    ref = f"refs/tags/{tag}"
    output = git("ls-remote", "--exit-code", f"https://github.com/{FRAMEWORK}.git", ref, ref + "^{}")
    refs = {name: sha for sha, name in (line.split() for line in output.splitlines())}
    return refs.get(ref + "^{}", refs[ref])


def sync(version, pin, update):
    for attempt in range(3):
        base = git("rev-parse", "HEAD")
        if not update or git("rev-parse", f"HEAD:{SUBMODULE}") == pin:
            return base
        git("update-index", "--cacheinfo", f"160000,{pin},{SUBMODULE}")
        git("-c", "user.name=github-actions[bot]",
            "-c", "user.email=41898282+github-actions[bot]@users.noreply.github.com",
            "commit", "-m", f"Pin ClaFi to {version}")
        push = subprocess.run(["git", "push", "origin", "HEAD:refs/heads/main"])
        if push.returncode == 0:
            return git("rev-parse", "HEAD")

        # A combined version bump can start the refresh and scene workflows together.
        git("fetch", "--no-tags", "origin", "refs/heads/main")
        if git("rev-parse", "FETCH_HEAD") == base or attempt == 2:
            push.check_returncode()
        git("switch", "--detach", "FETCH_HEAD")
        if read_version(VERSION_FILE) != version:
            raise RuntimeError(f"A newer change to {VERSION_FILE} superseded the request for {version}")


def main():
    version = read_version(VERSION_FILE)
    pin = release_commit(f"ClaFi-v{version}")
    revision = sync(version, pin, os.environ["UPDATE_PIN"] == "true")
    print(f"ClaFi {version} resolves to {pin}. Screensavers source: {revision}")
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        print(f"revision={revision}", f"pin={pin}", sep="\n", file=output)


if __name__ == "__main__":
    main()
