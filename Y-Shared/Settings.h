#pragma once

#include "SceneFactory.h"
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;

namespace MillSceneScreensavers
{
    struct Option
    {
        std::wstring_view label;
        std::vector<std::wstring_view> items;
        std::size_t selected{};
        std::wstring_view tooltip{};
        std::function<void(std::size_t)> apply{};
        bool checkbox{};

        void choose(std::size_t index);
    };

    class Settings
    {
    public:
        Settings();
        Settings(const Settings&) = delete;
        long save();
        ClaFi::PathArt::SceneTime timeAt(double seconds) const;
        bool useGpu() const { return renderer.selected == 1; }
        int scalePercent() const;
        unsigned frameInterval() const;

    private:
        ClaFi::Dom::Section m_document;
        ClaFi::Dom::Section& m_views;
    public:
        std::unique_ptr<ClaFi::PathArt::Scene> scene;
        std::vector<Option> appearance;
        float playbackRate{ 1.0f };
        Option renderer{ L"Renderer", {L"CPU", L"GPU (Direct2D)"} };
        Option resolution{ L"CPU render scale", {L"25%", L"33%", L"50%", L"75%", L"100%"}, 2 };
        Option frameRate{ L"Frame rate limit", {L"15 fps", L"30 fps", L"60 fps"}, 1 };
    private:
        void buildAppearance();
        void load();
        void visitOptions(const std::function<void(Option&, ClaFi::Dom::Section&)>& visit);
        std::wstring registryKey() const;
        ClaFi::PathArt::SceneWeather m_weather{};
    };
}
