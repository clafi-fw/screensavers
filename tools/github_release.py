"""Publish a ZIP to GitHub after checking the uploaded asset's digest."""

import hashlib
import json
import subprocess


def api(route, method="GET", payload=None):
    args = ["gh", "api", route, "--method", method]
    if payload is not None:
        args += ["--input", "-"]
    result = subprocess.run(args, input=json.dumps(payload) if payload is not None else None,
                            stdout=subprocess.PIPE, text=True, check=True)
    return json.loads(result.stdout)


def list_releases(repo):
    pages = subprocess.check_output(["gh", "api", "--paginate", "--slurp",
                                     f"repos/{repo}/releases?per_page=100"])
    return [release for page in json.loads(pages) for release in page]


def publish_archive(repo, releases, tag, title, body, path, *, make_latest):
    endpoint = f"repos/{repo}/releases"
    draft = next((release for release in releases if release["tag_name"] == tag), None)
    if draft and not draft["draft"]:
        if draft["prerelease"] or not any(a["name"] == path.name and a["state"] == "uploaded"
                                           for a in draft["assets"]):
            raise ValueError(f"{tag} already exists without the expected stable release asset")
        print(f"{tag} is already published.")
        return

    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    fields = {"name": title, "body": body, "target_commitish": commit, "prerelease": False,
              "make_latest": "true" if make_latest else "false"}
    if draft is None:
        draft = api(endpoint, "POST", {**fields, "tag_name": tag, "draft": True})
    route = f"{endpoint}/{draft['id']}"
    subprocess.run(["gh", "release", "upload", tag, str(path), "--repo", repo, "--clobber"], check=True)
    uploaded = next(asset for asset in api(route + "/assets") if asset["name"] == path.name)
    if uploaded["digest"] != "sha256:" + hashlib.sha256(path.read_bytes()).hexdigest():
        raise ValueError(f"Upload digest mismatch for {tag}")
    result = api(route, "PATCH", {**fields, "draft": False})
    print(result["html_url"])
