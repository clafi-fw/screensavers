#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "Settings.h"

import ClaFi.Controls.SceneOptions;
import ClaFi.Dom.Formats.ClaFi;
import ClaFi.Core.Dom_StdSerializers;

namespace ClaFiScreensavers
{
    using namespace ClaFi;

    namespace
    {
        std::wstring registryKey(std::wstring_view scene, bool legacy)
        {
            return std::wstring{ legacy ? L"Software\\MillScene Screensavers\\" : L"Software\\ClaFi Screensavers\\" }
                + std::wstring{ scene };
        }

        std::optional<std::wstring> readSettings(const std::wstring& key)
        {
            DWORD bytes{};
            if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Settings", RRF_RT_REG_SZ,
                nullptr, nullptr, &bytes) != ERROR_SUCCESS || bytes < sizeof(wchar_t) || bytes > 1024 * 1024)
                return {};

            std::wstring data(bytes / sizeof(wchar_t) + 1, L'\0');
            if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Settings", RRF_RT_REG_SZ,
                nullptr, data.data(), &bytes) != ERROR_SUCCESS)
                return {};

            data.resize(std::wcslen(data.c_str()));
            return data;
        }
    }

    Settings::Settings()
        : m_views{ m_document.addSection(L"View") }, scene{ createScene(m_views) }
    {
        const std::wstring legacy = registryKey(scene->name(), true);
        std::optional<std::wstring> data = readSettings(registryKey(scene->name(), false));
        if (!data)
            data = readSettings(legacy);

        Dom::Section previous;
        Dom::Section& old = previous.addSection(L"Performance");
        old.addValue(L"Renderer", std::wstring{});
        old.addValue(L"CPU render scale", std::wstring{});
        old.addValue(L"Frame rate limit", std::wstring{});
        DWORD full{}, bytes = sizeof(full);
        int scale = RegGetValueW(HKEY_CURRENT_USER, legacy.c_str(), L"FullResolution", RRF_RT_REG_DWORD,
            nullptr, &full, &bytes) == ERROR_SUCCESS && full == 1 ? 100 : 50;
        int limit = 0;
        if (data)
        {
            std::wistringstream stream{ *data };
            Dom::FileFormat::ClaFi{}.loadSectionFromStream(previous, stream);
            for (const int percent : AppContext::k_renderScalePercents)
                if ((old / L"CPU render scale").get<std::wstring>() == std::format(L"{}%", percent))
                    scale = percent;

            for (const int fps : { 15, 30, 60 })
                if ((old / L"Frame rate limit").get<std::wstring>() == std::format(L"{} fps", fps))
                    limit = fps;
        }
        Dom::Section& performance = m_document.addSection(L"Performance");
        graphics.backend = &performance.addValue(L"Backend", (old / L"Renderer").get<std::wstring>() == L"GPU (Direct2D)"
            ? BackendChoice::Gpu : BackendChoice::Cpu);
        graphics.renderScale = &performance.addValue(L"ScalePercent", scale);
        graphics.frameLimit = &performance.addValue(L"FrameLimit", limit);

        Dom::Section& appearance = m_document.addSection(L"Scene");
        if (scene->offersThemes())
        {
            appearance.addValue(L"Theme", std::wstring{ PathArt::Themes::allThemes.front().name });
            appearance.addValue(L"Particles", std::wstring{ Controls::k_weatherEffectNames.front() });
            appearance.addValue(L"Lightning", std::wstring{ L"Theme default" });
        }
        if (data)
        {
            std::wistringstream stream{ *data };
            Dom::FileFormat::ClaFi{}.loadSectionFromStream(m_document, stream);
            if (m_views.child(scene->name()))
                scene->restoreView(m_views.childSection(scene->name()));
        }
        if (std::ranges::find(AppContext::k_renderScalePercents, scalePercent()) == AppContext::k_renderScalePercents.end())
            graphics.renderScale->set(50);

        if (!frameInterval())
            graphics.frameLimit->set(0);

        if (scene->offersThemes())
        {
            const auto& themes = PathArt::Themes::allThemes;
            const auto found = std::ranges::find(themes, (appearance / L"Theme").get<std::wstring>(), &PathArt::SceneTheme::name);
            if (found != themes.end())
                theme = found - themes.begin();

            const auto& names = Controls::k_weatherEffectNames;
            const auto effect = std::ranges::find(names, (appearance / L"Particles").get<std::wstring>());
            if (effect != names.end())
                weather.effect = static_cast<PathArt::WeatherEffect>(effect - names.begin());

            const std::wstring lightning = (appearance / L"Lightning").get<std::wstring>();
            if (lightning == L"On" || lightning == L"Off")
                weather.lightning = lightning == L"On";

            scene->wearTheme(theme);
            scene->setWeather(weather);
        }
    }

    long Settings::save()
    {
        if (m_views.child(scene->name()))
            scene->storeView(m_views.childSection(scene->name()));

        if (scene->offersThemes())
        {
            Dom::Section& appearance = m_document.childSection(L"Scene");
            (appearance / L"Theme").set(std::wstring{ PathArt::Themes::allThemes[theme].name });
            (appearance / L"Particles").set(std::wstring{ Controls::k_weatherEffectNames[static_cast<std::size_t>(weather.effect)] });
            (appearance / L"Lightning").set(std::wstring{ !weather.lightning ? L"Theme default" : *weather.lightning ? L"On" : L"Off" });
        }
        std::wostringstream stream;
        Dom::FileFormat::ClaFi{}.saveSectionToStream(m_document, stream);
        const std::wstring data = std::move(stream).str();
        return RegSetKeyValueW(HKEY_CURRENT_USER, registryKey(scene->name(), false).c_str(), L"Settings", REG_SZ,
            data.c_str(), static_cast<DWORD>((data.size() + 1) * sizeof(wchar_t)));
    }

    PathArt::SceneTime Settings::timeAt(const double seconds) const
    {
        const double cycles = seconds / scene->cycleDuration().count();
        const double whole = std::floor(cycles);
        const float fraction = std::min(static_cast<float>(cycles - whole), std::nextafter(1.0f, 0.0f));
        return { fraction, static_cast<std::int64_t>(whole) };
    }

    bool Settings::useGpu() const { return graphics.backend->get() == BackendChoice::Gpu; }
    int Settings::scalePercent() const { return graphics.renderScale->get(); }
    unsigned Settings::frameInterval() const { return frameIntervalMs(graphics.frameLimit->get()); }
}
