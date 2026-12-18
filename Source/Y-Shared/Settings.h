#pragma once

#include "SceneFactory.h"
import ClaFi.Platform.Windows.FormWindow;
import ClaFi.App.Settings;
import ClaFi.App.WindowApplication;
import ClaFi.Core.Context.AppContext;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;

namespace ClaFiScreensavers
{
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
        void setPlaybackDisplay(const ClaFi::PlatformImplementation::Windows::DisplayInfo*);

        std::unique_ptr<ClaFi::PathArt::Scene> scene;
        std::size_t theme{};
        ClaFi::PathArt::SceneWeather weather{};
        std::wstring selectedScreen; // Empty selects Mirror.
    };
}
