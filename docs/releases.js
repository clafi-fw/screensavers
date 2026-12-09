(() => {
  const cacheAge = 60 * 60 * 1000;
  const versions = new Intl.Collator("en", { numeric: true });

  async function latestReleases(repository, projects, archiveName) {
    const cacheKey = `screensavers.releases.v3.${repository}`;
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

        let assets = release.assets.filter(asset => asset.state === "uploaded");
        if (archiveName) {
          const filename = archiveName(project, tag);
          assets = assets.filter(asset => asset.name === filename);
          if (!assets.length)
            continue;
        }
        const files = assets.map(asset => ({ name: asset.name, size: asset.size, url: asset.browser_download_url }));
        releases[project] = { version, page: release.html_url, files };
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
  const fallbackSizes = new Map([...document.querySelectorAll(".file-size")].map(label => [label, label.textContent]));
  const demo = document.querySelector("[data-millscene]");
  const demoVersion = demo.href.split("-v").pop();
  let sceneReleases = {};
  let demoRelease;
  let megabytes;
  const projects = new Set(cards.map(card => card.id));
  projects.add("pack");
  function archiveName(project, tag) {
    return project === "pack" ? "ClaFi-Screensavers-windows-x64.zip" : `${tag}-windows-x64.zip`;
  }

  function formatMegabytes(size) {
    const unit = screensaverTranslations[document.documentElement.lang].megabyteUnit ?? "MB";
    return `${megabytes.format(size)} ${unit}`;
  }

  function updateDownload(link, sizeLabel, file) {
    link.href = file.url;
    sizeLabel.textContent = formatMegabytes(file.size / 1_000_000);
  }

  function renderSceneDownloads() {
    const releaseLabel = screensaverTranslations[document.documentElement.lang].releaseLabel;
    for (const card of cards) {
      const release = sceneReleases[card.id];
      const notes = card.querySelector(".release");
      if (release) {
        updateDownload(card.querySelector(".download"), card.querySelector(".file-size"), release.files[0]);
        notes.href = release.page;
        notes.textContent = `v${release.version}`;
      }
      const name = card.querySelector("h3").textContent;
      notes.setAttribute("aria-label", releaseLabel.replace("{name}", name).replace("{version}", notes.textContent.slice(1)));
    }
    if (sceneReleases.pack) {
      for (const link of document.querySelectorAll("[data-pack-download]"))
        updateDownload(link, link.querySelector(".file-size"), sceneReleases.pack.files[0]);
      document.querySelector("[data-pack-release]").href = sceneReleases.pack.page;
    }
  }

  function renderDemoDownload() {
    if (!demoRelease || versions.compare(demoRelease.version, demoVersion) < 0)
      return;
    demo.href = demoRelease.page;
    const sizes = [];
    for (const [platform, suffix] of [["Windows", "-windows-x64.zip"], ["Linux", "-linux-x86_64.tar.gz"]]) {
      const file = demoRelease.files.find(asset => asset.name.endsWith(suffix));
      if (file)
        sizes.push(`${platform} ${formatMegabytes(file.size / 1_000_000)}`);
    }
    document.getElementById("millscene-sizes").textContent = sizes.join(" · ");
  }

  function localizeDownloads() {
    megabytes = new Intl.NumberFormat(document.documentElement.lang, {
      minimumFractionDigits: 2, maximumFractionDigits: 2, useGrouping: false,
    });
    for (const [label, english] of fallbackSizes)
      label.textContent = english.replace(/(\d+\.\d+) MB/g, (_, size) => formatMegabytes(Number(size)));
    renderSceneDownloads();
    renderDemoDownload();
  }
  document.addEventListener("gallerylanguagechange", localizeDownloads);
  localizeDownloads();

  // The links in the HTML remain usable if either repository is unavailable.
  latestReleases("screensavers", projects, archiveName).then(releases => {
    sceneReleases = releases;
    renderSceneDownloads();
  }).catch(() => { });
  latestReleases("cpp", new Set(["MillScene"])).then(releases => {
    demoRelease = releases.MillScene;
    renderDemoDownload();
  }).catch(() => { });
})();
