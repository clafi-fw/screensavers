#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.ChaseScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::ChaseScene>();
    }
}
