#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.HighWireScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::HighWireScene>();
    }
}
