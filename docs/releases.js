(() => {
  const cacheAge = 60 * 60 * 1000;
  const versions = new Intl.Collator("en", { numeric: true });

  async function latestReleases(repository, projects, archiveName) {
    const cacheKey = `screensavers.releases.${repository}`;
    try {
      const cached = JSON.parse(sessionStorage.getItem(cacheKey));
      if (cached && Date.now() - cached.at < cacheAge)
        return cached.releases;
    } catch { }

    const releases = {};
    let url = `https://api.github.com/repos/clafi-fw/${repository}/releases?per_page=100`;
    while (url) {
      const response = await fetch(url, { headers: { Accept: "application/vnd.github+json" } });
      if (!response.ok)
        throw new Error(`GitHub answered ${response.status}`);

      for (const release of await response.json()) {
        const tag = release.tag_name;
        const match = /^(.+)-v(\d+\.\d+\.\d+)$/.exec(tag);
        if (release.draft || release.prerelease || !match || !projects.has(match[1]))
          continue;
        const [, project, version] = match;
        const previous = releases[project];
        if (previous && versions.compare(version, previous.version) <= 0)
          continue;

        let download;
        if (archiveName) {
          const filename = archiveName(project, tag);
          const asset = release.assets.find(a => a.name === filename && a.state === "uploaded");
          if (!asset)
            continue;
          download = asset.browser_download_url;
        }
        releases[project] = { version, page: release.html_url, download };
      }

      const next = /<([^>]+)>;\s*rel="next"/.exec(response.headers.get("Link") || "");
      url = next?.[1];
    }

    try {
      sessionStorage.setItem(cacheKey, JSON.stringify({ at: Date.now(), releases }));
    } catch { }
    return releases;
  }

  const cards = [...document.querySelectorAll(".scene[id]")];
  const projects = new Set(cards.map(card => card.id));
  projects.add("pack");
  function archiveName(project, tag) {
    return project === "pack" ? "ClaFi-Screensavers-windows-x64.zip" : `${tag}-windows-x64.zip`;
  }

  // The links in the HTML remain usable if either repository is unavailable.
  latestReleases("screensavers", projects, archiveName).then(releases => {
    for (const card of cards) {
      const release = releases[card.id];
      if (!release)
        continue;
      card.querySelector(".download").href = release.download;
      const notes = card.querySelector(".release");
      notes.href = release.page;
      notes.textContent = `v${release.version}`;
      notes.setAttribute("aria-label", `${card.querySelector("h3").textContent} release ${release.version}`);
    }
    if (releases.pack) {
      for (const link of document.querySelectorAll("[data-pack-download]"))
        link.href = releases.pack.download;
      document.querySelector("[data-pack-release]").href = releases.pack.page;
    }
  }).catch(() => { });

  latestReleases("cpp", new Set(["MillScene"])).then(releases => {
    const link = document.querySelector("[data-millscene]");
    const linkedVersion = link.href.split("-v").pop();
    if (releases.MillScene && versions.compare(releases.MillScene.version, linkedVersion) > 0)
      link.href = releases.MillScene.page;
  }).catch(() => { });
})();
