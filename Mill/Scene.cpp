#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.MillScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::MillScene>();
    }
}
