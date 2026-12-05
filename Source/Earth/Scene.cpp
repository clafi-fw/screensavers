#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.EarthScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::EarthScene>();
    }
}
