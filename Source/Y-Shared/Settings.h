#pragma once

#include "SceneFactory.h"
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
    public:
        Settings(ClaFi::WindowApplicationBase&, std::unique_ptr<ClaFi::PathArt::Scene>);
        Settings(const Settings&) = delete;
        static ClaFi::Dom::Dt::Section schema(SaverScene&);
        void save();
        ClaFi::PathArt::SceneTime timeAt(double seconds) const;

        std::unique_ptr<ClaFi::PathArt::Scene> scene;
        std::size_t theme{};
        ClaFi::PathArt::SceneWeather weather{};
        std::wstring selectedScreen; // Empty selects Mirror.
    };
}
