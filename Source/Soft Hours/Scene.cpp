#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.SoftHoursScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::SoftHoursScene>(ClaFi::Text{
            L"Inspired by Salvador Dal\u00ed's ",
            ClaFi::LinkText{ L"https://www.moma.org/collection/works/79018", L"The Persistence of Memory" },
            L" (1931)."
        });
    }
}
