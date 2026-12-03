#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.CometScene;

namespace MillSceneScreensavers
{
    std::unique_ptr<ClaFi::PathArt::Scene> createScene(ClaFi::Dom::Section& views)
    {
        return makeScene<ClaFi::PathArt::CometScene>(views);
    }
}
