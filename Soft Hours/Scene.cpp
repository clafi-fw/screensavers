#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.SoftHoursScene;

namespace MillSceneScreensavers
{
    std::unique_ptr<ClaFi::PathArt::Scene> createScene()
    {
        return std::make_unique<ClaFi::PathArt::SoftHoursScene>();
    }
}
