#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.SoftHoursScene;

namespace MillSceneScreensavers
{
    std::unique_ptr<ClaFi::PathArt::Scene> createScene(ClaFi::Dom::Section& views)
    {
        return makeScene<ClaFi::PathArt::SoftHoursScene>(views);
    }
}
