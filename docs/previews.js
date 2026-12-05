(() => {
  const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");
  const hover = matchMedia("(any-hover: hover)");
  let active;

  function stop() {
    if (!active)
      return;
    const video = active;
    active = null;
    video.pause();
    video.remove();
    video.removeAttribute("src");
    video.load();
  }

  function play(media) {
    if (reducedMotion.matches || document.hidden || active?.parentNode === media)
      return;
    stop();
    const video = document.createElement("video");
    active = video;
    video.muted = true;
    video.loop = true;
    video.playsInline = true;
    video.setAttribute("aria-hidden", "true");
    video.addEventListener("playing", () => video.classList.add("playing"), { once: true });
    const finish = () => {
      if (active === video)
        stop();
    };
    video.addEventListener("error", finish, { once: true });
    video.src = media.dataset.preview;
    media.append(video);
    video.play().catch(finish);
  }

  for (const media of document.querySelectorAll(".scene-media[data-preview]")) {
    const card = media.closest(".scene");
    const leave = () => {
      if (active?.parentNode === media)
        stop();
    };
    card.addEventListener("pointerenter", event => {
      if (hover.matches && event.pointerType !== "touch")
        play(media);
    });
    card.addEventListener("pointerleave", leave);
    card.addEventListener("focusin", event => {
      if (!card.contains(event.relatedTarget) && event.target.matches(":focus-visible"))
        play(media);
    });
    card.addEventListener("focusout", event => {
      if (!card.contains(event.relatedTarget))
        leave();
    });
  }

  reducedMotion.addEventListener("change", stop);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden)
      stop();
  });
})();
