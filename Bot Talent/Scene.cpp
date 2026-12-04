#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.BotTalentScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::BotTalentScene>();
    }
}
