#include "Frame.h"

namespace ClaFiScreensavers
{
    using namespace ClaFi;

    void drawScene(Settings& settings, Graphics::Canvas& canvas, const FloatRect& bounds, double seconds)
    {
        settings.scene->prepare({ bounds, canvas.transform(), canvas.backend()->type() });
        settings.scene->animationTick();
        settings.scene->draw(canvas, bounds, settings.timeAt(seconds));
    }

    Graphics::Bitmap* drawFrame(Settings& settings, Graphics::Canvas& canvas,
        const IntSize size, const double seconds)
    {
        const IntRect frame{ 0, 0, size.x, size.y };
        canvas.beginPaint(nullptr, frame);
        drawScene(settings, canvas, frame.toFloat(), seconds);
        Graphics::Bitmap* bitmap{};
        canvas.endPaint(nullptr, frame, bitmap);
        return bitmap;
    }
}
