#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.HighWireScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::HighWireScene>(ClaFi::Text{
            ClaFi::LinkText{ L"https://screensavers.clafi.dev/high-wire/", L"Inside High Wire" }
        });
    }
}
