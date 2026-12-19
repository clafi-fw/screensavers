#pragma once

#include "Settings.h"
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFiScreensavers
{
    struct PlaybackTime
    {
        double offset{};
        std::chrono::steady_clock::time_point start{ std::chrono::steady_clock::now() };

        [[nodiscard]] double seconds() const;
    };

    void drawScene(ClaFi::PathArt::Scene&, ClaFi::Graphics::Canvas&, const ClaFi::FloatRect&, double seconds);
    ClaFi::Graphics::Bitmap* drawFrame(ClaFi::PathArt::Scene&, ClaFi::Graphics::Canvas&,
        ClaFi::IntSize, double seconds);
}
