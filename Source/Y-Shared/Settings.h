#pragma once

#include "SceneFactory.h"
import ClaFi.App.Settings;
import ClaFi.App.WindowApplication;
import ClaFi.Core.Context.AppContext;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;

namespace ClaFiScreensavers
{
    struct Screen;
    inline constexpr double k_fallbackFrameRate = 60.0;

    class Settings
    {
    private:
        ClaFi::WindowApplicationBase& m_app;
    public:
        Settings(ClaFi::WindowApplicationBase&, std::unique_ptr<ClaFi::PathArt::Scene>);
        Settings(const Settings&) = delete;
        static ClaFi::Dom::Dt::Section schema(SaverScene&);
        void save();
        ClaFi::PathArt::SceneTime timeAt(double seconds) const;
        double frameLimit() const;
        void setFrameLimit(double fps);
        void setPlaybackDisplay(const Screen*);
        bool automaticFrameRate() const { return m_automaticFrameRate; }
        double displayFrameRate() const { return m_displayFrameRate; }

        std::unique_ptr<ClaFi::PathArt::Scene> scene;
        std::size_t theme{};
        ClaFi::PathArt::SceneWeather weather{};
        std::wstring selectedScreen; // Empty selects Mirror.
    private:
        bool m_automaticFrameRate{};
        double m_displayFrameRate{ k_fallbackFrameRate };
    };
}
