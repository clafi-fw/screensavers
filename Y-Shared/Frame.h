#pragma once

#include "Settings.h"
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace MillSceneScreensavers
{
    ClaFi::Graphics::Bitmap* drawFrame(Settings&, ClaFi::Graphics::Canvas&,
        void* presenter, ClaFi::IntSize, double seconds);
}
