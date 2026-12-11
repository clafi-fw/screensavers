#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "Settings.h"
#include "Screens.h"

import ClaFi.PathArt.Controls.SceneOptions;
import ClaFi.Dom.Formats.ClaFi;
import ClaFi.Core.Dom_StdSerializers;

namespace ClaFiScreensavers
{
    using namespace ClaFi;

    namespace
    {
        struct PlaybackWriteLock
        {
            explicit PlaybackWriteLock(std::wstring_view scene)
            {
                const std::wstring name = std::format(L"Local\\ClaFi Screensavers Playback {}", scene);
                handle = CreateMutexW(nullptr, FALSE, name.c_str());
                if (!handle)
                    throw std::system_error(GetLastError(), std::system_category(), "Could not open playback lock");
                const DWORD result = WaitForSingleObject(handle, INFINITE);
                if (result == WAIT_FAILED)
                {
                    const DWORD error = GetLastError();
                    CloseHandle(handle);
                    throw std::system_error(error, std::system_category(), "Could not lock playback position");
                }
            }

            ~PlaybackWriteLock()
            {
                ReleaseMutex(handle);
                CloseHandle(handle);
            }

            PlaybackWriteLock(const PlaybackWriteLock&) = delete;
            PlaybackWriteLock& operator=(const PlaybackWriteLock&) = delete;
            HANDLE handle{};
        };

        std::wstring settingsRevision(const std::filesystem::path& path)
        {
            std::error_code error;
            const auto time = std::filesystem::last_write_time(path, error);
            return error ? L"" : std::to_wstring(time.time_since_epoch().count());
        }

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

    Dom::Dt::Section Settings::schema(SaverScene& saver)
    {
        return {
            Dom::Dt::Section{ L"Scene",
                Dom::Dt::Value{ L"Theme", std::wstring{ PathArt::Themes::allThemes.front().name } },
                Dom::Dt::Value{ L"Particles", std::wstring{ PathArt::Controls::k_weatherEffectNames.front() } },
                Dom::Dt::Value{ L"Lightning", std::wstring{ L"Theme default" } }
            },
            Dom::Dt::Section{ L"View", std::move(saver.viewSchema) },
            Dom::Dt::Section{ L"Screens", Dom::Dt::Value{ L"ShowOn", std::wstring{} },
                Dom::Dt::Value{ L"AutoFrameRate", false } }
        };
    }

    static void importRegistrySettings(WindowApplicationBase& app, std::wstring_view scene)
    {
        const std::wstring legacy = registryKey(scene, true);
        auto data = readSettings(registryKey(scene, false));
        if (!data)
            data = readSettings(legacy);

        DWORD full{}, bytes = sizeof(full);
        const bool fullResolution = RegGetValueW(HKEY_CURRENT_USER, legacy.c_str(), L"FullResolution",
            RRF_RT_REG_DWORD, nullptr, &full, &bytes) == ERROR_SUCCESS && full == 1;
        if (fullResolution)
            app.context().renderScale()->set(100);
        if (!data)
            return;

        Dom::Section previous;
        auto& performance = previous.addSection(L"Performance");
        auto& renderer = performance.addValue(L"Renderer", std::wstring{});
        auto& scaleLabel = performance.addValue(L"CPU render scale", std::wstring{});
        auto& limitLabel = performance.addValue(L"Frame rate limit", std::wstring{});
        auto& backend = performance.addValue(L"Backend", std::wstring{});
        auto& renderScale = performance.addValue(L"ScalePercent", -1);
        auto& frameLimit = performance.addValue(L"FrameLimit", -1);
        for (const auto key : { L"View", L"Scene" })
            previous.addSection(key).merge(app.config().childSection(key));
        std::wistringstream stream{ *data };
        Dom::FileFormat::ClaFi{}.loadSectionFromStream(previous, stream);

        int scale = fullResolution ? 100 : 50, limit = 0;
        for (const int percent : AppContext::k_renderScalePercents)
            if (scaleLabel.get() == std::format(L"{}%", percent))
                scale = percent;
        for (const int fps : { 15, 30, 60, 120 })
            if (limitLabel.get() == std::format(L"{} fps", fps))
                limit = fps;

        for (const auto key : { L"View", L"Scene" })
            app.config().childSection(key).merge(previous.childSection(key));
        const bool gpu = backend.get().empty() ? renderer.get() == L"GPU (Direct2D)" : backend.get() == L"GPU";
        if (renderScale.get() >= 0)
            scale = renderScale.get();
        if (frameLimit.get() >= 0)
            limit = frameLimit.get();
        if (std::ranges::find(AppContext::k_renderScalePercents, scale) == AppContext::k_renderScalePercents.end())
            scale = 50;
        app.context().backendChoice()->set(gpu ? BackendChoice::Gpu : BackendChoice::Cpu);
        app.context().renderScale()->set(scale);
        app.context().frameLimit()->set(static_cast<double>(limit));
    }

    Settings::Settings(WindowApplicationBase& app, std::unique_ptr<PathArt::Scene> value)
        : m_app{ app }, scene{ std::move(value) }
    {
        m_settingsRevision = settingsRevision(app.config().path());
        if (!std::filesystem::exists(app.config().path()))
            importRegistrySettings(app, scene->name());
        auto& screens = app.config().childSection(L"Screens");
        selectedScreen = (screens / L"ShowOn").get<std::wstring>();
        auto& automatic = screens / L"AutoFrameRate";
        if (automatic.get<bool>())
        {
            app.context().frameLimit()->set(0.0);
            automatic.set(false);
        }
        auto& views = app.config().childSection(L"View");
        if (views.child(scene->name()))
            scene->restorePlayback(views.childSection(scene->name()));
        if (scene->offersPlaybackResume() && scene->resumePlayback())
            restorePlaybackTime();
        auto& appearance = app.config().childSection(L"Scene");
        if (scene->offersThemes())
        {
            const auto& themes = PathArt::Themes::allThemes;
            const auto found = std::ranges::find(themes, (appearance / L"Theme").get<std::wstring>(), &PathArt::SceneTheme::name);
            if (found != themes.end())
                theme = found - themes.begin();

            const auto& names = PathArt::Controls::k_weatherEffectNames;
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

    void Settings::save()
    {
        auto& screens = m_app.config().childSection(L"Screens");
        (screens / L"ShowOn").set(selectedScreen);
        auto& views = m_app.config().childSection(L"View");
        if (views.child(scene->name()))
            scene->storePlayback(views.childSection(scene->name()));

        if (scene->offersThemes())
        {
            Dom::Section& appearance = m_app.config().childSection(L"Scene");
            (appearance / L"Theme").set(std::wstring{ PathArt::Themes::allThemes[theme].name });
            (appearance / L"Particles").set(std::wstring{ PathArt::Controls::k_weatherEffectNames[static_cast<std::size_t>(weather.effect)] });
            (appearance / L"Lightning").set(std::wstring{ !weather.lightning ? L"Theme default" : *weather.lightning ? L"On" : L"Off" });
        }
        m_app.config().saveOrThrow();
    }

    void Settings::restorePlaybackTime()
    {
        Dom::Section record;
        auto& revision = record.addValue(L"SettingsRevision", std::wstring{});
        auto& seconds = record.addValue(L"PlaybackSeconds", -1.0);
        const auto path = m_app.config().path().parent_path() / L"Playback.cfg";
        std::error_code error;
        if (Dom::FileFormat::ClaFi{}.loadSectionFromFile(record, path, error)
            && revision.get() == m_settingsRevision && std::isfinite(seconds.get()) && seconds.get() >= 0.0)
            scene->setPlaybackSeconds(seconds.get());
    }

    void Settings::savePlaybackTime() const
    {
        if (!scene->offersPlaybackResume() || !scene->resumePlayback())
            return;
        const PlaybackWriteLock lock{ scene->name() };
        const auto configPath = m_app.config().path();
        if (settingsRevision(configPath) != m_settingsRevision)
            return;

        Dom::Section record;
        record.addValue(L"SettingsRevision", m_settingsRevision);
        record.addValue(L"PlaybackSeconds", scene->playbackSeconds());
        const auto path = configPath.parent_path() / L"Playback.cfg";
        const auto temporary = configPath.parent_path() / std::format(L"Playback.{}.tmp", GetCurrentProcessId());
        try
        {
            std::filesystem::create_directories(path.parent_path());
            Dom::FileFormat::ClaFi{}.saveSectionToFileOrThrow(record, temporary);
            std::filesystem::rename(temporary, path);
        }
        catch (const std::system_error&)
        {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
    }

    PathArt::SceneTime Settings::timeAt(const double seconds) const
    {
        return scene->timeAt(seconds);
    }

    double Settings::frameLimit() const
    {
        return m_app.context().playbackFrameRate();
    }

    void Settings::setPlaybackDisplay(const Screen* screen)
    {
        m_app.context().setPlaybackDisplaySize(screen ? screen->bounds.dimensions() : IntSize{});
        m_app.context().setPlaybackDisplayRate(screen ? screen->refreshHz : 0.0);
    }
}
