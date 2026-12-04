#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.SoftHoursScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::SoftHoursScene>();
    }
}
