#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.OrreryScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::OrreryScene>();
    }
}
