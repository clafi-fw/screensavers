#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.OrreryScene;

namespace MillSceneScreensavers
{
    std::unique_ptr<ClaFi::PathArt::Scene> createScene()
    {
        return std::make_unique<ClaFi::PathArt::OrreryScene>();
    }
}
