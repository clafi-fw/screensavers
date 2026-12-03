#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.OrreryScene;

namespace ClaFiScreensavers
{
    std::unique_ptr<ClaFi::PathArt::Scene> createScene(ClaFi::Dom::Section& views)
    {
        return makeScene<ClaFi::PathArt::OrreryScene>(views);
    }
}
