#include "Frame.h"

namespace MillSceneScreensavers
{
    using namespace ClaFi;

    Graphics::Bitmap* drawFrame(Settings& settings, Graphics::Canvas& canvas,
        void* presenter, const IntSize size, const double seconds)
    {
        const IntRect frame{ 0, 0, size.x, size.y };
        const FloatRect bounds = frame.toFloat();
        settings.scene->prepare({ bounds, canvas.transform(), canvas.backend()->type() });
        settings.scene->animationTick();
        canvas.beginPaint(presenter, frame);
        settings.scene->draw(canvas, bounds, settings.timeAt(seconds));
        Graphics::Bitmap* bitmap{};
        canvas.endPaint(presenter, frame, bitmap);
        return bitmap;
    }
}
