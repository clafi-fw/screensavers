#include "Frame.h"

namespace ClaFiScreensavers
{
    using namespace ClaFi;

    double PlaybackTime::seconds() const
    {
        const auto elapsed = std::chrono::steady_clock::now() - start;
        return offset + std::chrono::duration<double>(elapsed).count();
    }

    void drawScene(PathArt::Scene& scene, Graphics::Canvas& canvas, const FloatRect& bounds, double seconds)
    {
        scene.prepare(PathArt::SceneParams::FromCanvas(canvas, bounds));
        scene.animationTick();
        scene.drawPlayback(canvas, bounds, scene.timeAt(seconds));
    }

    Graphics::Bitmap* drawFrame(PathArt::Scene& scene, Graphics::Canvas& canvas,
        const IntSize size, const double seconds)
    {
        const IntRect frame = IntRect::FromSize(size);
        canvas.beginPaint(nullptr, frame);
        drawScene(scene, canvas, frame.toFloat(), seconds);
        Graphics::Bitmap* bitmap{};
        canvas.endPaint(nullptr, frame, bitmap);
        return bitmap;
    }
}
