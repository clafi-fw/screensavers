#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.CometScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::CometScene>();
    }
}
