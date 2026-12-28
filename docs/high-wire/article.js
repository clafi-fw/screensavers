(() => {
  document.addEventListener("gallerylanguagechange", () => {
    const language = document.documentElement.lang;
    const dates = new Intl.DateTimeFormat(language === "en" ? "en-GB" : language,
      { day: "numeric", month: "long", year: "numeric", timeZone: "UTC" });
    for (const date of document.querySelectorAll("time[datetime]"))
      date.textContent = dates.format(new Date(date.dateTime));
  });

  function addSteps(sequence, controls, panels) {
    controls.innerHTML = `
      <span class="step-count" role="status"></span>
      <select aria-label="Drawing stage" data-i18n-label="wire.steps.stage"></select>
      <button type="button" aria-label="Previous stage" data-i18n-label="wire.steps.previous">←</button>
      <button type="button" aria-label="Next stage" data-i18n-label="wire.steps.next">→</button>`;
    const count = controls.querySelector(".step-count");
    const menu = controls.querySelector("select");
    const [back, forward] = controls.querySelectorAll("button");
    for (const panel of panels) {
      const option = new Option(panel.dataset.choice);
      option.dataset.i18n = panel.dataset.i18nChoice;
      menu.add(option);
    }

    function show(i) {
      const step = (i + panels.length) % panels.length;
      menu.selectedIndex = step;
      count.textContent = (step + 1) + " / " + panels.length;
      controls.style.setProperty("--progress", (step + 1) / panels.length * 100 + "%");
      panels.forEach((item, index) => item.hidden = index !== step);
    }
    menu.addEventListener("change", () => show(menu.selectedIndex));
    back.addEventListener("click", () => show(menu.selectedIndex - 1));
    forward.addEventListener("click", () => show(menu.selectedIndex + 1));
    controls.addEventListener("keydown", event => {
      if (event.target === menu || !["ArrowLeft", "ArrowRight"].includes(event.key))
        return;
      event.preventDefault();
      show(menu.selectedIndex + (event.key === "ArrowLeft" ? -1 : 1));
    });
    sequence.prepend(controls);
    show(0);
  }

  for (const sequence of document.querySelectorAll(".sequence")) {
    const panels = [...sequence.querySelectorAll("[data-choice]")];
    const controls = document.createElement("div");
    controls.className = "choices";
    if (sequence.hasAttribute("data-steps")) {
      addSteps(sequence, controls, panels);
      continue;
    }
    function select(panel) {
      panels.forEach((item, index) => {
        item.hidden = item !== panel;
        controls.children[index].setAttribute("aria-pressed", item === panel);
      });
    }
    for (const panel of panels) {
      const button = document.createElement("button");
      button.type = "button";
      button.textContent = panel.dataset.choice;
      button.dataset.i18n = panel.dataset.i18nChoice;
      button.addEventListener("click", () => select(panel));
      controls.append(button);
    }
    sequence.prepend(controls);
    select(panels[0]);
  }

  const viewer = document.querySelector("dialog");
  if (!viewer.showModal)
    return;

  const stage = viewer.querySelector(".stage");
  const caption = viewer.querySelector(".caption");
  const position = viewer.querySelector(".position");
  const zoom = viewer.querySelector(".zoom");
  const previous = viewer.querySelector(".previous");
  const next = viewer.querySelector(".next");
  let items = [];
  let index;

  function setZoom(enlarged, x = .5, y = .5) {
    zoom.setAttribute("aria-pressed", enlarged);
    stage.classList.toggle("enlarged", enlarged);
    const image = stage.querySelector("img");
    if (!image)
      return;
    if (!enlarged) {
      image.style.removeProperty("width");
      return;
    }
    const ratio = image.naturalWidth / image.naturalHeight;
    image.style.width = 2 * Math.min(stage.clientWidth, stage.clientHeight * ratio) + "px";
    stage.scrollLeft = image.clientWidth * x - stage.clientWidth / 2;
    stage.scrollTop = image.clientHeight * y - stage.clientHeight / 2;
  }

  function showImage(i) {
    index = (i + items.length) % items.length;
    const link = items[index];
    const image = new Image();
    image.alt = link.querySelector("img").alt;
    image.src = link.href;
    stage.replaceChildren(image);
    setZoom(false);
    zoom.hidden = false;
    previous.hidden = next.hidden = items.length < 2;
    position.textContent = (index + 1) + " / " + items.length;
    const figure = link.closest("figure");
    const heading = figure?.dataset.choice || (figure && link.textContent.trim());
    const label = figure?.querySelector(".description") || figure?.querySelector("figcaption") || link;
    caption.textContent = (label.innerText || label.textContent).trim().replace(/\s*\n+\s*/g, " · ");
    if (heading) {
      const title = document.createElement("strong");
      title.textContent = heading;
      caption.prepend(title);
    }
  }

  function toggleZoom(event) {
    const image = stage.querySelector("img");
    if (!image?.naturalWidth)
      return;
    if (stage.classList.contains("enlarged"))
      return setZoom(false);
    if (event.target !== image)
      return setZoom(true);
    const scale = Math.min(image.width / image.naturalWidth, image.height / image.naturalHeight);
    setZoom(true, .5 + (event.offsetX - image.width / 2) / (image.naturalWidth * scale),
      .5 + (event.offsetY - image.height / 2) / (image.naturalHeight * scale));
  }

  function openViewer() {
    document.querySelectorAll("main video").forEach(video => video.pause());
    viewer.showModal();
  }

  function followsLink(event) {
    return event.button === 0 && !event.ctrlKey && !event.metaKey && !event.shiftKey && !event.altKey;
  }

  for (const group of document.querySelectorAll("[data-gallery]")) {
    const links = [...group.querySelectorAll("a:not(.play)")];
    links.forEach((link, i) => {
      link.setAttribute("aria-haspopup", "dialog");
      link.addEventListener("click", event => {
        if (!followsLink(event))
          return;
        event.preventDefault();
        items = links;
        showImage(i);
        openViewer();
      });
    });
  }

  function playVideo(event) {
    if (!followsLink(event))
      return;
    event.preventDefault();
    const movie = document.createElement("video");
    movie.controls = movie.muted = movie.playsInline = true;
    const link = event.currentTarget;
    movie.src = link.href;
    movie.setAttribute("aria-label", link.dataset.videoTitle);
    items = [];
    stage.replaceChildren(movie);
    previous.hidden = next.hidden = zoom.hidden = true;
    position.textContent = link.dataset.videoTitle;
    caption.textContent = "";
    openViewer();
    movie.play().catch(() => {
      if (movie.error && movie.isConnected)
        caption.textContent = screensaverTranslations[document.documentElement.lang]["wire.viewer.error"]
          ?? "The video could not be played.";
    });
  }

  for (const link of document.querySelectorAll(".play")) {
    link.setAttribute("aria-haspopup", "dialog");
    link.addEventListener("click", playVideo);
  }

  zoom.addEventListener("click", toggleZoom);
  stage.addEventListener("click", toggleZoom);
  previous.addEventListener("click", () => showImage(index - 1));
  next.addEventListener("click", () => showImage(index + 1));
  viewer.addEventListener("keydown", event => {
    if (items.length < 2 || stage.classList.contains("enlarged"))
      return;
    if (event.key === "ArrowLeft" || event.key === "ArrowRight") {
      event.preventDefault();
      showImage(index + (event.key === "ArrowLeft" ? -1 : 1));
    }
  });
  viewer.querySelector(".close").addEventListener("click", () => viewer.close());
  viewer.addEventListener("close", () => {
    if (viewer.open)
      return;
    const menu = items[index]?.closest("[data-steps]")?.querySelector("select");
    if (menu && menu.selectedIndex !== index) {
      menu.selectedIndex = index;
      menu.dispatchEvent(new Event("change"));
      items[index].focus({ preventScroll: true });
    }
    stage.querySelector("video")?.pause();
    stage.replaceChildren();
    setZoom(false);
    items = [];
  });
})();
