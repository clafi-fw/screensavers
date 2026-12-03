#pragma once

#include "SceneFactory.h"
import ClaFi.App.Settings;
import ClaFi.Core.Context.AppContext;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;

namespace ClaFiScreensavers
{
    class Settings
    {
    private:
        ClaFi::Dom::Section m_document;
        ClaFi::Dom::Section& m_views;
    public:
        Settings();
        Settings(const Settings&) = delete;
        long save();
        ClaFi::PathArt::SceneTime timeAt(double seconds) const;
        bool useGpu() const;
        int scalePercent() const;
        unsigned frameInterval() const;

        std::unique_ptr<ClaFi::PathArt::Scene> scene;
        std::size_t theme{};
        ClaFi::PathArt::SceneWeather weather{};
        ClaFi::GraphicsPreferences graphics{};
    };
}
