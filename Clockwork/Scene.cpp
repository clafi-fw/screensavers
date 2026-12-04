#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.ClockworkScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::ClockworkScene>();
    }
}
