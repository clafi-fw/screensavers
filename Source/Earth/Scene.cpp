#include "../Y-Shared/SceneFactory.h"

import ClaFi.PathArt.EarthScene;

namespace ClaFiScreensavers
{
    SaverScene sceneDefinition()
    {
        return makeScene<ClaFi::PathArt::EarthScene>(ClaFi::Text{
            L"Map data from ", ClaFi::LinkText{ L"https://naturalearthdata.com", L"Natural Earth" }, L"."
        });
    }
}
