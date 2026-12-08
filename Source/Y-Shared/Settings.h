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

    class Settings
    {
    private:
        ClaFi::WindowApplicationBase& m_app;
        std::wstring m_settingsRevision;
        void restorePlaybackTime();
    public:
        Settings(ClaFi::WindowApplicationBase&, std::unique_ptr<ClaFi::PathArt::Scene>);
        Settings(const Settings&) = delete;
        static ClaFi::Dom::Dt::Section schema(SaverScene&);
        void save();
        void savePlaybackTime() const;
        ClaFi::PathArt::SceneTime timeAt(double seconds) const;
        double frameLimit() const;
        void setPlaybackDisplay(const Screen*);

        std::unique_ptr<ClaFi::PathArt::Scene> scene;
        std::size_t theme{};
        ClaFi::PathArt::SceneWeather weather{};
        std::wstring selectedScreen; // Empty selects Mirror.
    };
}
