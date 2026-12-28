(() => {
  const picker = document.getElementById("gallery-language");
  const storageKey = "clafi.screensavers.language";

  function browserLanguage() {
    const preferences = navigator.languages?.length ? navigator.languages : [navigator.language];
    for (const tag of preferences) {
      if (!tag)
        continue;
      try {
        const locale = new Intl.Locale(tag);
        switch (locale.language) {
          case "de":
          case "en":
          case "es":
          case "fr":
          case "ru": return locale.language;
          case "pt": return "pt-PT";
          case "zh":
            if (locale.maximize().script === "Hans")
              return "zh-Hans";
        }
      } catch { }
    }
    return "en";
  }

  const messages = [];
  for (const [marker, attribute] of [
    ["data-i18n", null], ["data-i18n-alt", "alt"],
    ["data-i18n-label", "aria-label"], ["data-i18n-content", "content"],
    ["data-i18n-choice", "data-choice"], ["data-i18n-video", "data-video-title"],
  ]) {
    for (const element of document.querySelectorAll(`[${marker}]`)) {
      const english = attribute ? element.getAttribute(attribute) : element.textContent;
      messages.push({ element, attribute, key: element.getAttribute(marker), english });
    }
  }

  const sections = new Map();
  for (const template of document.querySelectorAll("template[data-for]")) {
    const target = document.getElementById(template.dataset.for);
    if (!sections.has(target))
      sections.set(target, new Map([["en", target.cloneNode(true)]]));
    sections.get(target).set(template.lang, template.content);
  }

  function applyLanguage() {
    const language = picker.value === "auto" ? browserLanguage() : picker.value;
    if (language === document.documentElement.lang)
      return;
    document.documentElement.lang = language;
    const translation = screensaverTranslations[language];
    for (const { element, attribute, key, english } of messages) {
      const value = translation[key] ?? english;
      if (attribute)
        element.setAttribute(attribute, value);
      else
        element.textContent = value;
    }
    for (const [target, variants] of sections) {
      const source = variants.get(language) ?? variants.get("en");
      target.replaceChildren(...source.cloneNode(true).childNodes);
    }
    for (const card of document.querySelectorAll(".scene")) {
      const name = card.querySelector("h3").textContent;
      card.querySelector(".download").setAttribute("aria-label", translation.downloadLabel.replace("{name}", name));
    }
    document.dispatchEvent(new Event("gallerylanguagechange"));
  }

  try {
    const saved = localStorage.getItem(storageKey);
    if (Array.from(picker.options).some(option => option.value === saved))
      picker.value = saved;
  } catch { }
  picker.addEventListener("change", () => {
    try {
      if (picker.value === "auto")
        localStorage.removeItem(storageKey);
      else
        localStorage.setItem(storageKey, picker.value);
    } catch { }
    applyLanguage();
  });
  window.addEventListener("languagechange", applyLanguage);
  applyLanguage();
  picker.closest("label").hidden = false;
})();
