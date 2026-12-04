#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.GhostScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::GhostScene>();
    }
}
