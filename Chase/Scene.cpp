#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.ChaseScene;

namespace ClaFiScreensavers
{
    std::unique_ptr<ClaFi::PathArt::Scene> createScene(ClaFi::Dom::Section& views)
    {
        return makeScene<ClaFi::PathArt::ChaseScene>(views);
    }
}
