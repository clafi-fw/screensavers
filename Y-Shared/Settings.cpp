#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "Settings.h"

import ClaFi.Dom.Formats.ClaFi;
import ClaFi.Core.Dom_StdSerializers;

namespace MillSceneScreensavers
{
    using namespace ClaFi;

    void Option::choose(const std::size_t index)
    {
        if (index < items.size())
        {
            selected = index;
            if (apply)
                apply(index);
        }
    }

    Settings::Settings()
        : m_views{ m_document.addSection(L"View") }, scene{ createScene(m_views) }
    {
        buildAppearance();
        m_document.addSection(L"Scene").addValue(L"PlaybackRate", playbackRate);
        m_document.addSection(L"Performance");
        load();
    }

    void Settings::buildAppearance()
    {
        if (scene->offersThemes())
        {
            Option theme{ L"Theme", {} };
            for (const PathArt::SceneTheme& item : PathArt::Themes::allThemes)
                theme.items.push_back(item.name);
            theme.apply = [this](std::size_t index) { scene->wearTheme(index); };
            appearance.push_back(std::move(theme));
            appearance.push_back({ L"Particles", { L"Theme default", L"None", L"Rain", L"Snow",
                L"Falling petals", L"Blowing dust", L"Fireflies", L"Falling leaves" }, 0, {},
                [this](std::size_t index) {
                    m_weather.effect = static_cast<PathArt::WeatherEffect>(index);
                    scene->setWeather(m_weather);
                } });
            appearance.push_back({ L"Lightning", { L"Theme default", L"On", L"Off" }, 0, {},
                [this](std::size_t index) {
                    m_weather.lightning = index ? std::optional<bool>{ index == 1 } : std::nullopt;
                    scene->setWeather(m_weather);
                } });
        }
        if (scene->offersLooks())
        {
            appearance.push_back({ L"Look", { L"Stylized", L"Realistic" },
                static_cast<std::size_t>(scene->look()), {}, [this](std::size_t index) {
                    scene->setLook(static_cast<PathArt::SceneLook>(index));
                } });
        }
        const auto choices = scene->choices();
        const auto switches = scene->switches();
        for (std::size_t i = 0; i < choices.size(); ++i)
        {
            const auto& choice = choices[i];
            Option field{ choice.name, {choice.options.begin(), choice.options.end()},
                scene->chosenOption(i), choice.tooltip };
            if (const auto split = choice.combinedViewSwitch)
            {
                field.items.push_back(switches[*split]);
                if (scene->isSwitchOn(*split))
                    field.selected = choice.options.size();
            }
            field.apply = [this, i](std::size_t index) {
                const auto& choice = scene->choices()[i];
                if (index < choice.options.size())
                    scene->chooseOption(i, index);
                else
                    scene->setSwitch(*choice.combinedViewSwitch, true);
            };
            appearance.push_back(std::move(field));
        }
        for (std::size_t i = 0; i < switches.size(); ++i)
        {
            if (std::ranges::any_of(choices, [i](const auto& c) { return c.combinedViewSwitch == i; }))
                continue;
            appearance.push_back({ switches[i], {L"Off", L"On"}, scene->isSwitchOn(i) ? 1u : 0u,
                scene->switchTooltip(i), [this, i](std::size_t index) { scene->setSwitch(i, index != 0); }, true });
        }
    }

    std::wstring Settings::registryKey() const
    {
        return L"Software\\MillScene Screensavers\\" + std::wstring{ scene->name() };
    }

    void Settings::visitOptions(const std::function<void(Option&, Dom::Section&)>& visit)
    {
        auto& sceneOptions = m_document.childSection(L"Scene");
        for (Option& option : appearance)
            visit(option, sceneOptions);
        auto& performance = m_document.childSection(L"Performance");
        for (Option* option : { &renderer, &resolution, &frameRate })
            visit(*option, performance);
    }

    void Settings::load()
    {
        const std::wstring key = registryKey();
        DWORD full{}, bytes = sizeof(full);
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"FullResolution", RRF_RT_REG_DWORD,
            nullptr, &full, &bytes) == ERROR_SUCCESS && full == 1)
            resolution.selected = 4;
        visitOptions([](Option& option, Dom::Section& section) {
            section.addValue(option.label, std::wstring{ option.items[option.selected] });
        });
        bytes = 0;
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Settings", RRF_RT_REG_SZ,
            nullptr, nullptr, &bytes) == ERROR_SUCCESS && bytes >= sizeof(wchar_t) && bytes <= 1024 * 1024)
        {
            std::wstring data(bytes / sizeof(wchar_t) + 1, L'\0');
            if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Settings", RRF_RT_REG_SZ,
                nullptr, data.data(), &bytes) == ERROR_SUCCESS)
            {
                std::wistringstream stream{ data.c_str() };
                Dom::FileFormat::ClaFi{}.loadSectionFromStream(m_document, stream);
                if (m_views.child(scene->name()))
                    scene->restoreView(m_views.childSection(scene->name()));
            }
        }
        const float rate = (m_document / L"Scene" / L"PlaybackRate").get<float>();
        playbackRate = std::isfinite(rate) ? std::clamp(rate, -16.0f, 16.0f) : 1.0f;
        visitOptions([](Option& option, Dom::Section& section) {
            const std::wstring value = (section / option.label).get<std::wstring>();
            const auto found = std::ranges::find(option.items, value);
            option.choose(found == option.items.end() ? option.selected : found - option.items.begin());
        });
    }

    long Settings::save()
    {
        if (m_views.child(scene->name()))
            scene->storeView(m_views.childSection(scene->name()));
        visitOptions([](Option& option, Dom::Section& section) {
            (section / option.label).set(std::wstring{ option.items[option.selected] });
        });
        (m_document / L"Scene" / L"PlaybackRate").set(playbackRate);
        std::wostringstream stream;
        Dom::FileFormat::ClaFi{}.saveSectionToStream(m_document, stream);
        const std::wstring data = std::move(stream).str();
        return RegSetKeyValueW(HKEY_CURRENT_USER, registryKey().c_str(), L"Settings", REG_SZ,
            data.c_str(), static_cast<DWORD>((data.size() + 1) * sizeof(wchar_t)));
    }

    PathArt::SceneTime Settings::timeAt(const double seconds) const
    {
        const double cycles = seconds / scene->cycleDuration().count();
        const double whole = std::floor(cycles);
        auto ordinal = static_cast<std::int64_t>(whole);
        // ClaFi 0.1.0 uses Chase's cycle as a table index. Its tree, obstacle and roadside
        // sequences repeat together after twenty cycles, including when playback runs backwards.
        if (ordinal < 0 && scene->name() == L"Chase")
            ordinal = (ordinal % 20 + 20) % 20;
        const float fraction = std::min(static_cast<float>(cycles - whole), std::nextafter(1.0f, 0.0f));
        return { fraction, ordinal };
    }

    int Settings::scalePercent() const
    {
        constexpr std::array scales{ 25, 33, 50, 75, 100 };
        return scales[resolution.selected];
    }

    unsigned Settings::frameInterval() const
    {
        constexpr std::array<unsigned, 3> intervals{ 67, 33, 17 };
        return intervals[frameRate.selected];
    }
}
