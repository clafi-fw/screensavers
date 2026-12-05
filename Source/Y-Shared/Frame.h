#pragma once

#include "Settings.h"
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFiScreensavers
{
    void drawScene(Settings&, ClaFi::Graphics::Canvas&, const ClaFi::FloatRect&, double seconds);
    ClaFi::Graphics::Bitmap* drawFrame(Settings&, ClaFi::Graphics::Canvas&,
        ClaFi::IntSize, double seconds);
}
