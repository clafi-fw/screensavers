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
      <span class="step-name"></span>
      <button type="button" aria-label="Previous stage" data-i18n-label="wire.steps.previous">←</button>
      <button type="button" aria-label="Next stage" data-i18n-label="wire.steps.next">→</button>
      <input class="step-slider" type="range" min="1" max="${panels.length}" value="1"
        aria-label="Drawing stage" data-i18n-label="wire.steps.stage">`;
    const count = controls.querySelector(".step-count");
    const name = controls.querySelector(".step-name");
    const slider = controls.querySelector("input");
    const [back, forward] = controls.querySelectorAll("button");

    function show() {
      const step = slider.valueAsNumber;
      count.textContent = step + " / " + panels.length;
      name.textContent = panels[step - 1].dataset.choice;
      slider.setAttribute("aria-valuetext", count.textContent + " · " + name.textContent);
      panels.forEach((item, index) => item.hidden = index + 1 !== step);
    }
    function move(delta) {
      slider.value = (slider.valueAsNumber - 1 + delta + panels.length) % panels.length + 1;
      slider.dispatchEvent(new Event("input"));
    }
    slider.addEventListener("input", show);
    document.addEventListener("gallerylanguagechange", show);
    back.addEventListener("click", () => move(-1));
    forward.addEventListener("click", () => move(1));
    controls.addEventListener("keydown", event => {
      if (event.target === slider || !["ArrowLeft", "ArrowRight"].includes(event.key))
        return;
      event.preventDefault();
      move(event.key === "ArrowLeft" ? -1 : 1);
    });
    sequence.prepend(controls);
    show();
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
    controls.addEventListener("keydown", event => {
      if (event.key !== "ArrowLeft" && event.key !== "ArrowRight")
        return;
      event.preventDefault();
      const current = panels.findIndex(panel => !panel.hidden);
      const delta = event.key === "ArrowLeft" ? -1 : 1;
      const index = (current + delta + panels.length) % panels.length;
      select(panels[index]);
      controls.children[index].focus();
    });
    sequence.prepend(controls);
    select(panels.find(panel => panel.hasAttribute("data-initial")) ?? panels[0]);
  }

  function onVideoFrame(movie, display) {
    if (movie.requestVideoFrameCallback) {
      function update(now, frame) {
        display(frame.mediaTime);
        movie.requestVideoFrameCallback(update);
      }
      movie.requestVideoFrameCallback(update);
    } else {
      movie.addEventListener("timeupdate", () => display(movie.currentTime));
    }
  }

  function setupCar() {
    const demo = document.getElementById("car-painter");
    const stage = demo.querySelector(".choices input");
    const movie = demo.querySelector("video");
    const controls = demo.querySelector(".car-controls");
    const button = controls.querySelector("button");
    const [play, pause] = button.children;
    const frame = controls.querySelector("input");
    const speed = controls.querySelector("select");
    const error = demo.querySelector('[role="alert"]');
    const frames = Number(frame.max) + 1;

    // Each frame holds a 2 × 3 grid of stages on the left and their opacity masks on the right.
    function showLayer() {
      const index = stage.valueAsNumber - 1;
      movie.style.left = -100 * (index % 2) + "%";
      movie.style.top = -100 * Math.floor(index / 2) + "%";
    }
    stage.addEventListener("input", showLayer);
    showLayer();

    function setSpeed() {
      movie.defaultPlaybackRate = movie.playbackRate = Number(speed.value);
    }
    speed.addEventListener("change", setSpeed);
    setSpeed();

    async function seek() {
      movie.pause();
      if (movie.readyState < HTMLMediaElement.HAVE_METADATA) {
        movie.addEventListener("loadedmetadata", seek, { once: true });
        movie.preload = "auto";
        return;
      }
      // Some static servers ignore byte ranges. A local copy lets the browser seek.
      if ((!movie.seekable.length || !movie.seekable.end(0)) && /^https?:/.test(movie.src)) {
        if (button.disabled) return;
        button.disabled = true;
        try {
          const response = await fetch(movie.src);
          if (!response.ok) throw new Error(response.statusText);
          const clip = URL.createObjectURL(await response.blob());
          movie.addEventListener("loadedmetadata", seek, { once: true });
          movie.src = clip;
        } catch {
          error.hidden = false;
        } finally {
          button.disabled = false;
        }
        return;
      }
      // Seek to the middle of the selected frame, clear of rounding at its edges.
      movie.currentTime = (frame.valueAsNumber + .5) / frames * movie.duration;
    }
    frame.addEventListener("input", seek);

    onVideoFrame(movie, seconds => {
      if (!movie.paused) frame.value = Math.floor(seconds / movie.duration * frames + .001);
    });
    movie.addEventListener("error", () => error.hidden = false);
    movie.addEventListener("ended", () => frame.value = frame.max);
    function updateButton() {
      play.hidden = !movie.paused;
      pause.hidden = movie.paused;
    }
    movie.addEventListener("play", updateButton);
    movie.addEventListener("pause", updateButton);
    button.addEventListener("click", () => {
      if (movie.paused) {
        error.hidden = true;
        movie.play().catch(reason => {
          if (reason.name !== "AbortError") error.hidden = false;
        });
      } else {
        movie.pause();
      }
    });
    document.addEventListener("visibilitychange", () => {
      if (document.hidden) movie.pause();
    });
    new IntersectionObserver(([entry]) => {
      if (!entry.isIntersecting) movie.pause();
    }).observe(movie.parentElement);
  }
  setupCar();

  // Match High Wire's single-precision angle before taking the sine in double precision.
  function random(seed, shift) {
    const f = Math.fround;
    const angle = f(f(seed * f(12.9898)) + f(shift));
    return f(Math.abs(Math.sin(angle)) * 43758.5453 % 1);
  }

  function setupClouds() {
    const demo = document.querySelector(".cloud-demo");
    const bank = demo.querySelector("#cloud-bank");
    const first = demo.querySelector("#cloud-first g");
    const stack = demo.querySelector("#cloud-stack");
    const count = demo.querySelector("output");
    const slider = demo.querySelector("input[type=range]");
    const outline = demo.querySelector("input[type=checkbox]");

    function showWisps() {
      const n = slider.valueAsNumber;
      count.value = n + " / " + slider.max;
      slider.setAttribute("aria-valuetext", count.value);
      Array.from(stack.children).forEach((wisp, i) => {
        wisp.style.display = i < n ? "" : "none";
        wisp.classList.toggle("outlined", outline.checked && i === n - 1);
      });
    }

    function drawBank() {
      stack.replaceChildren();
      for (let i = 0; i < Number(slider.max); ++i) {
        const seed = bank.selectedIndex * 23 + i;
        const x = 160 * (random(seed, 1) - .5);
        const y = 13 * random(seed, 2);
        const length = 11 + 61 * random(seed, 4.9);
        const thickness = 1 + 4.3 * random(seed, 9.1);
        const wisp = document.createElementNS(stack.namespaceURI, "use");
        wisp.setAttribute("href", "#cloud-wisp");
        wisp.setAttribute("transform", `translate(${x} ${y}) scale(${length} ${thickness})`);
        stack.append(wisp);
        if (i === 0) {
          const scale = Math.min(86 / length, 14 / thickness);
          first.setAttribute("transform", `translate(0 2) scale(${length * scale} ${thickness * scale})`);
        }
      }
      showWisps();
    }

    bank.addEventListener("change", drawBank);
    slider.addEventListener("input", showWisps);
    outline.addEventListener("change", showWisps);
    drawBank();
    demo.hidden = false;
  }

  setupClouds();

  function setupStars() {
    const demo = document.querySelector(".star-demo");
    const canvas = demo.querySelector("canvas");
    const sky = canvas.getContext("2d");
    if (!sky)
      return;
    const template = demo.querySelector("template").content.firstElementChild;
    const shape = template.querySelector(".star-icon path");
    const sparkle = new Path2D(shape.getAttribute("d"));
    sky.fillStyle = shape.getAttribute("fill");

    // The sky strip starts 90 scene units down, at two pixels per unit.
    const moon = { x: 711, y: 323.55, radius: 38 };
    const top = 106.583;
    const unit = 670 / 600;
    const cycle = 40;
    const stars = Array.from({ length: 240 }, (_, i) => {
      const down = random(i, 1);
      const x = 1392 * random(i, 0);
      const y = top + (moon.y - top) * down;
      const rate = Math.floor(1 + 3 * random(i, 2));
      const radius = 1 + 2 * random(i, 3);
      const fade = Math.max(0, (down - .2) / .8);
      const light = (.22 + .78 * random(i, 4) ** 2) * (1 - .85 * fade ** 2 * (3 - 2 * fade));
      const visible = Math.hypot(x - moon.x, y - moon.y) > moon.radius + radius * unit;
      return { x: x * 2, y: (y - 90) * 2, rate, radius, light, visible, phase: i };
    });

    // Keep the part below zero for the dotted curve. The rays stop at zero.
    function rayLength(star, time) {
      const wave = Math.sin(star.phase + time * 2 * Math.PI * star.rate / cycle);
      return star.radius * (wave + .6) / 1.6;
    }

    function opacity(star, length) {
      return length > 0 ? star.light * (.55 + .45 * length / star.radius) : 0;
    }

    const samples = [26, 145, 115].map(index => {
      const star = stars[index];
      const row = template.cloneNode(true);
      row.querySelector("b").textContent = star.rate === 3 ? "13⅓" : cycle / star.rate;
      const icon = row.querySelector(".star-icon path");
      const cursor = row.querySelector(".star-plot g");
      const height = length => 74 - 22 * length;
      const wave = Array.from({ length: 501 }, (_, x) => rayLength(star, cycle * x / 500));
      const point = (length, x) => x + " " + height(length).toFixed(2);
      const points = wave.map((length, x) => point(Math.max(0, length), x)).join(" ");
      row.querySelector(".star-cut").setAttribute("points", wave.map(point).join(" "));
      row.querySelector(".star-length").setAttribute("points", points);
      row.querySelector(".star-wave").setAttribute("d", "M0 74L" + points + "L500 74Z");
      demo.querySelector(".star-axis").before(row);
      return time => {
        const length = Math.max(0, rayLength(star, time));
        icon.setAttribute("transform", "scale(" + 14 * length + ")");
        icon.setAttribute("opacity", opacity(star, length));
        cursor.setAttribute("transform", "translate(" + 500 * time / cycle + " 0)");
        cursor.lastElementChild.setAttribute("transform", "translate(0 " + height(length) + ")");
      };
    });

    const slider = demo.querySelector("input");
    const toggle = demo.querySelector("button");
    const speed = demo.querySelector("select");
    const clock = demo.querySelector("output");
    const suffix = demo.querySelector('[data-i18n="wire.stars.unit"]');
    let seconds;
    let time = slider.valueAsNumber;
    let frame;
    let last;

    function showTime() {
      clock.value = seconds.format(slider.valueAsNumber) + " " + suffix.textContent;
      slider.setAttribute("aria-valuetext", clock.value);
    }

    function localize() {
      seconds = new Intl.NumberFormat(document.documentElement.lang, {
        minimumFractionDigits: 1, maximumFractionDigits: 1
      });
      showTime();
    }

    function draw() {
      sky.resetTransform();
      sky.clearRect(0, 0, canvas.width, canvas.height);
      for (const star of stars) {
        const length = rayLength(star, time);
        if (!star.visible || length <= 0)
          continue;
        const radius = 2 * unit * length;
        sky.setTransform(radius, 0, 0, radius, star.x, star.y);
        // The sky uses the scene's opacity. The enlarged samples show the full brightness curve.
        sky.globalAlpha = .42 * opacity(star, length);
        sky.fill(sparkle);
      }
      for (const update of samples)
        update(time);
      slider.value = time;
      showTime();
    }

    function tick(now) {
      time = (time + Math.max(0, now - last) * Number(speed.value) / 1000) % cycle;
      last = now;
      draw();
      frame = requestAnimationFrame(tick);
    }

    function play(on) {
      toggle.firstElementChild.hidden = on;
      toggle.lastElementChild.hidden = !on;
      cancelAnimationFrame(frame);
      if (on) {
        last = performance.now();
        frame = requestAnimationFrame(tick);
      }
    }

    toggle.addEventListener("click", () => play(!toggle.firstElementChild.hidden));
    slider.addEventListener("input", () => {
      play(false);
      time = slider.valueAsNumber;
      draw();
    });
    document.addEventListener("visibilitychange", () => {
      if (document.hidden) play(false);
    });
    document.addEventListener("gallerylanguagechange", localize);
    new IntersectionObserver(([entry]) => {
      if (!entry.isIntersecting)
        play(false);
    }).observe(demo);
    localize();
    draw();
    demo.hidden = false;
  }

  setupStars();

  function setupTrafficGuide() {
    const guide = document.querySelector(".traffic-guide");
    const movie = document.querySelector("#traffic-events video");

    function playAt(event, seconds) {
      if (!followsLink(event))
        return;
      event.preventDefault();
      movie.currentTime = seconds;
      movie.scrollIntoView({ block: "nearest" });
      movie.play().catch(error => {
        if (error.name !== "AbortError")
          movie.focus();
      });
    }

    function linkTimes() {
      const language = screensaverTranslations[document.documentElement.lang];
      const label = language["wire.flow.play"] ?? "Play from {time}";
      for (const item of guide.querySelectorAll("li")) {
        const text = item.textContent;
        const parts = [];
        let start = 0;
        for (const match of text.matchAll(/\{(\d+):(\d{2})\}/g)) {
          const seconds = Number(match[1]) * 60 + Number(match[2]);
          const link = document.createElement("a");
          link.href = movie.getAttribute("src") + "#t=" + seconds;
          link.textContent = match[0];
          link.setAttribute("aria-label", label.replace("{time}", match[0].slice(1, -1)));
          link.addEventListener("click", event => playAt(event, seconds));
          parts.push(text.slice(start, match.index), link);
          start = match.index + match[0].length;
        }
        if (start)
          item.replaceChildren(...parts, text.slice(start));
      }
    }

    document.addEventListener("gallerylanguagechange", linkTimes);
    linkTimes();
  }

  setupTrafficGuide();

  function setupTrafficCounts() {
    const section = document.getElementById("traffic-events");
    const movie = section.querySelector("video");
    const counts = section.querySelector(".traffic-counts");
    const [incoming, outgoing] = counts.querySelectorAll("strong");
    const fps = 24;
    let last;

    function display(seconds) {
      const frame = Math.floor(seconds * fps + .001);
      const entry = highWireCounts.findLast(([start]) => start <= frame);
      if (!entry || entry === last)
        return;
      last = entry;
      incoming.textContent = entry[1];
      outgoing.textContent = entry[2];
    }

    display(0);
    counts.hidden = false;
    movie.addEventListener("error", () => { counts.hidden = true; });
    onVideoFrame(movie, display);
  }

  if (typeof highWireCounts !== "undefined")
    setupTrafficCounts();

  function setupContents() {
    const nav = document.getElementById("contents");
    const list = nav.querySelector(".chapters");
    const index = document.querySelector(".chapter-index");
    const drawer = document.getElementById("contents-drawer");
    const toggle = document.querySelector(".contents-toggle");
    const main = document.querySelector("main");
    const wide = matchMedia("(min-width: 82.5rem)");
    const entries = [];

    function expand(group, open) {
      const button = group.querySelector("button");
      if (button) {
        button.setAttribute("aria-expanded", open);
        group.querySelector("ul").hidden = !open;
      }
    }

    for (const group of list.children) {
      const link = group.querySelector("a");
      const section = document.getElementById(link.hash.slice(1));
      entries.push({ group, link, target: section });
      if (!section.closest("article"))
        continue;
      const shortcut = document.createElement("li");
      shortcut.append(link.cloneNode(true));
      index.append(shortcut);

      const button = document.createElement("button");
      const children = document.createElement("ul");
      link.id = "chapter-" + section.id;
      children.id = "topics-" + section.id;
      button.type = "button";
      button.setAttribute("aria-labelledby", link.id);
      button.setAttribute("aria-controls", children.id);
      button.addEventListener("click", () => expand(group, children.hidden));
      group.append(button, children);
      expand(group, false);

      for (const heading of section.querySelectorAll("h3")) {
        const target = heading.closest("[id]");
        const item = document.createElement("li");
        const topic = document.createElement("a");
        topic.href = "#" + target.id;
        const title = heading.querySelector("[data-i18n]") ?? heading;
        topic.dataset.i18n = title.dataset.i18n;
        topic.textContent = title.textContent;
        item.append(topic);
        children.append(item);
        entries.push({ group, link: topic, target });
      }
    }

    let active;
    let width = innerWidth;
    let anchor;
    function revealCurrent() {
      if (!wide.matches && !drawer.open)
        return;
      const link = active.link.closest("[hidden]") ? active.group.firstElementChild : active.link;
      const bounds = list.getBoundingClientRect();
      const row = link.getBoundingClientRect();
      if (row.top < bounds.top || row.bottom > bounds.bottom)
        list.scrollTop += row.top - bounds.top - (bounds.height - row.height) / 2;
    }

    function track() {
      // Keep a followed link in view when the page reflows across breakpoints.
      if (width !== innerWidth && anchor?.link.hash === location.hash)
        anchor.target.scrollIntoView();
      width = innerWidth;
      anchor = undefined;
      const line = Math.max(100, Math.min(innerHeight * .2, 160));
      let next = entries[0];
      let top = -Infinity;
      for (const entry of entries) {
        const y = entry.target.getBoundingClientRect().top;
        if (y >= -1 && y <= line && entry.link.hash === location.hash)
          anchor = entry;
        // Two articles can sit side by side. Honor the link the reader followed.
        if (y <= line && (y > top || (y === top && location.hash === entry.link.hash))) {
          next = entry;
          top = y;
        }
      }
      if (anchor)
        next = anchor;
      else if (scrollY + innerHeight >= document.documentElement.scrollHeight - 1)
        next = entries.at(-1);
      if (next === active)
        return;
      active?.link.removeAttribute("aria-current");
      if (active?.group !== next.group) {
        active?.group.classList.remove("active");
        if (active)
          expand(active.group, false);
        next.group.classList.add("active");
      }
      expand(next.group, true);
      next.link.setAttribute("aria-current", "location");
      active = next;
      revealCurrent();
    }

    function layout() {
      drawer.close();
      toggle.hidden = wide.matches;
      if (wide.matches)
        main.before(nav);
      else
        drawer.append(nav);
      track();
    }

    toggle.addEventListener("click", () => {
      drawer.showModal();
      revealCurrent();
    });
    nav.querySelector(".contents-heading button").addEventListener("click", () => drawer.close());
    drawer.addEventListener("click", event => {
      if (event.target === drawer)
        drawer.close();
    });
    nav.addEventListener("click", event => {
      const link = event.target.closest("a");
      if (link && followsLink(event)) {
        expand(link.closest(".chapters > div"), true);
        drawer.close();
      }
    });
    wide.addEventListener("change", layout);
    window.addEventListener("scroll", track, { passive: true });
    window.addEventListener("hashchange", track);
    window.addEventListener("resize", () => {
      track();
      revealCurrent();
    });
    new ResizeObserver(track).observe(main);
    layout();
  }

  setupContents();

  const viewer = document.getElementById("viewer");
  if (!viewer.showModal)
    return;

  const stage = viewer.querySelector(".stage");
  const caption = viewer.querySelector(".caption");
  const position = viewer.querySelector(".position");
  const viewerSlider = viewer.querySelector(".step-slider");
  const previous = viewer.querySelector(".previous");
  const next = viewer.querySelector(".next");
  const pictures = new Map();
  let items = [];
  let index;
  let pending;

  function mediaItem(link) {
    const thumbnails = [...link.querySelectorAll("img")];
    const video = link.type.startsWith("video/") || link.hasAttribute("data-video-title");
    const kind = video ? "video" : link.hasAttribute("data-before") ? "comparison" : "picture";
    const inline = kind === "comparison" && link.closest(".comparison");
    if (inline)
      addSplitter(inline);
    return { link, kind, thumbnails, inline };
  }

  function stepItem(delta) {
    const from = pending?.index ?? index;
    showItem((from + delta + items.length) % items.length);
  }

  function loadPictures(item, priority) {
    if (pictures.has(item))
      return pictures.get(item);

    const { link, kind, thumbnails } = item;
    const sources = kind === "comparison" ? [link.dataset.before, link.href] : [link.href];
    const images = sources.map((src, i) => {
      const thumbnail = thumbnails[i];
      const image = new Image();
      image.alt = thumbnail.alt;
      image.style.aspectRatio = `auto ${thumbnail.getAttribute("width")} / ${thumbnail.getAttribute("height")}`;
      image.fetchPriority = priority;
      image.src = src;
      return image;
    });
    const ready = Promise.all(images.map((image, i) => image.decode().catch(() => {
      if (thumbnails[i].src !== image.src)
        image.src = thumbnails[i].src;
    })));
    const entry = { images, ready };
    pictures.set(item, entry);
    return entry;
  }

  function preloadNeighbors() {
    const before = items[(index + items.length - 1) % items.length];
    const after = items[(index + 1) % items.length];
    for (const item of pictures.keys()) {
      if (item !== items[index] && item !== before && item !== after)
        pictures.delete(item);
    }
    for (const item of [before, after]) {
      if (item.kind !== "video")
        loadPictures(item, "low");
    }
  }

  function itemCaption({ link, inline }) {
    const text = document.createElement("span");
    const figure = link.closest("figure");
    const heading = inline ? link.getAttribute("aria-label") : figure?.dataset.choice || (figure && link.textContent.trim());
    const label = figure?.querySelector(".description") || figure?.querySelector("figcaption") || link;
    text.textContent = (label.innerText || label.textContent).trim().replace(/\s*\n+\s*/g, " · ");
    if (heading) {
      const title = document.createElement("strong");
      title.textContent = heading;
      text.prepend(title);
    }
    return text;
  }

  function addSplitter(frame, source) {
    const [left, right] = frame.querySelectorAll("span");
    const splitter = document.createElement("input");
    splitter.type = "range";
    splitter.value = source?.value ?? frame.querySelector("a")?.dataset.split ?? 50;
    function split() {
      const value = splitter.valueAsNumber;
      frame.style.setProperty("--split", value + "%");
      splitter.setAttribute("aria-valuetext", `${left.textContent} ${value}% · ${right.textContent} ${100 - value}%`);
    }
    function localize() {
      const labels = screensaverTranslations[document.documentElement.lang];
      splitter.setAttribute("aria-label", labels["wire.viewer.splitter"] ?? "Before and after comparison");
      const link = frame.querySelector("a");
      if (link)
        link.title = labels["wire.viewer.enlarge"] ?? "Enlarge comparison";
      split();
    }
    splitter.addEventListener("input", () => {
      split();
      if (source) {
        source.value = splitter.value;
        source.dispatchEvent(new Event("input"));
      }
    });
    if (frame.isConnected)
      document.addEventListener("gallerylanguagechange", localize);
    localize();
    frame.append(splitter);
  }

  function comparison(images, { inline, thumbnails }) {
    const frame = document.createElement("div");
    frame.className = "comparison";
    const thumbnail = thumbnails[0];
    stage.style.setProperty("--ratio", thumbnail.getAttribute("width") / thumbnail.getAttribute("height"));
    frame.append(...images);
    if (inline) {
      for (const label of inline.querySelectorAll("span"))
        frame.append(label.cloneNode(true));
    } else {
      const labels = screensaverTranslations[document.documentElement.lang];
      const left = document.createElement("span");
      const right = document.createElement("span");
      left.textContent = labels["wire.viewer.before"] ?? "Before";
      right.textContent = labels["wire.viewer.after"] ?? "After";
      frame.append(left, right);
    }
    addSplitter(frame, inline?.querySelector("input"));
    return frame;
  }

  function videoPlayer({ link, thumbnails }) {
    const movie = document.createElement("video");
    movie.controls = movie.muted = movie.playsInline = true;
    if (thumbnails.length)
      movie.poster = thumbnails[0].src;
    movie.setAttribute("aria-label", link.dataset.videoTitle || link.textContent.trim() || thumbnails[0]?.alt
      || screensaverTranslations[document.documentElement.lang]["wire.viewer.video"] || "Video");
    movie.addEventListener("error", () => {
      const error = document.createElement("p");
      error.setAttribute("role", "alert");
      error.textContent = screensaverTranslations[document.documentElement.lang]["wire.viewer.error"]
        ?? "The video could not be played.";
      movie.replaceWith(error);
    });
    movie.src = link.href;
    return movie;
  }

  async function showItem(i) {
    const item = items[i];
    let media;
    if (item.kind === "video") {
      media = videoPlayer(item);
    } else {
      const { images, ready } = loadPictures(item, "high");
      // Keep the current item and caption together until both sides of a comparison are ready.
      if (viewer.open) {
        const request = { index: i };
        pending = request;
        await ready;
        if (!viewer.open || pending !== request)
          return;
      }
      media = item.kind === "comparison" ? comparison(images, item) : images[0];
    }
    pending = null;
    displayItem(i, media);
    preloadNeighbors();
    if (item.kind === "video")
      media.play().catch(() => {}); // The player controls remain available if autoplay is blocked.
  }

  function displayItem(i, media) {
    index = i;
    stage.querySelector("video")?.pause();
    stage.replaceChildren(media);
    const current = caption.children[index];
    const { link, thumbnails } = items[index];
    position.textContent = current ? (index + 1) + " / " + items.length : link.dataset.videoTitle;
    if (!viewerSlider.hidden) {
      viewerSlider.value = index + 1;
      const name = current.querySelector("strong")?.textContent || link.textContent.trim()
        || link.dataset.videoTitle || thumbnails[0]?.alt || media.getAttribute("aria-label");
      viewerSlider.setAttribute("aria-valuetext", position.textContent + " · " + name);
    }
    for (const text of caption.children)
      text.hidden = text !== current;
    if (current)
      current.scrollTop = 0;
  }

  function followsLink(event) {
    return event.button === 0 && !event.ctrlKey && !event.metaKey && !event.shiftKey && !event.altKey;
  }

  function bindGallery(links, group) {
    const gallery = links.map(mediaItem);
    links.forEach((link, i) => {
      link.setAttribute("aria-haspopup", "dialog");
      link.addEventListener("click", event => {
        if (!followsLink(event))
          return;
        event.preventDefault();
        document.querySelectorAll("main video").forEach(video => video.pause());
        items = gallery;
        stage.classList.toggle("depth-layers", !!group?.closest("#depth"));
        viewerSlider.hidden = previous.hidden = next.hidden = items.length < 2;
        viewerSlider.max = items.length;
        viewerSlider.setAttribute("aria-label", group?.querySelector(".step-slider")?.getAttribute("aria-label")
          ?? screensaverTranslations[document.documentElement.lang]["wire.viewer.item"] ?? "Gallery item");
        caption.replaceChildren(...(group ? items.map(itemCaption) : []));
        showItem(i);
        viewer.showModal();
        // Scrubbing uses thumbnails and posters, without starting any videos.
        for (const item of items) {
          for (const thumbnail of item.thumbnails)
            thumbnail.loading = "eager";
        }
      });
    });
  }

  for (const group of document.querySelectorAll("[data-gallery]")) {
    const links = [...group.querySelectorAll('a:has(img), a[type^="video/"], a[data-video-title]')]
      .filter(link => link.closest("[data-gallery]") === group && !link.classList.contains("play"));
    bindGallery(links, group);
  }
  for (const link of document.querySelectorAll(".play"))
    bindGallery([link]);

  stage.addEventListener("click", () => {
    if (items.length > 1 && items[index].kind === "picture")
      stepItem(1);
  });
  previous.addEventListener("click", () => stepItem(-1));
  next.addEventListener("click", () => stepItem(1));
  viewerSlider.addEventListener("input", () => {
    pending = null;
    const i = viewerSlider.valueAsNumber - 1;
    const item = items[i];
    const cached = pictures.get(item)?.images;
    const loaded = image => image.complete && image.naturalWidth;
    if (item.kind === "picture" && cached?.every(loaded))
      displayItem(i, cached[0]);
    else if (item.thumbnails.length && item.thumbnails.every(loaded)) {
      const previews = item.thumbnails.map(thumbnail => thumbnail.cloneNode());
      displayItem(i, item.kind === "comparison" ? comparison(previews, item) : previews[0]);
    }
  });
  viewerSlider.addEventListener("change", () => showItem(viewerSlider.valueAsNumber - 1));
  viewer.addEventListener("keydown", event => {
    if (event.target.matches("input, video") || items.length < 2)
      return;
    if (event.key === "ArrowLeft" || event.key === "ArrowRight") {
      event.preventDefault();
      stepItem(event.key === "ArrowLeft" ? -1 : 1);
    }
  });
  viewer.querySelector(".close").addEventListener("click", () => viewer.close());
  viewer.addEventListener("close", () => {
    if (viewer.open)
      return;
    const link = items[index]?.link;
    const panel = link?.closest("figure[data-choice]");
    if (panel?.hidden) {
      const controls = panel.parentElement.querySelector(".choices");
      const slider = controls.querySelector(".step-slider");
      if (slider) {
        slider.value = index + 1;
        slider.dispatchEvent(new Event("input"));
      } else {
        controls.children[index].click();
      }
      link.focus({ preventScroll: true });
    }
    pending = null;
    pictures.clear();
    stage.querySelector("video")?.pause();
    stage.replaceChildren();
    items = [];
  });
})();
