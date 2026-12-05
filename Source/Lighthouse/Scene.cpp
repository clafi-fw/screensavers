#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.LighthouseScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::LighthouseScene>();
    }
}
