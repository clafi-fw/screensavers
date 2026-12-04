#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.JellyfishScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::JellyfishScene>();
    }
}
