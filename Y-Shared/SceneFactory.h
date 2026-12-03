#pragma once

import ClaFi.PathArt.Scene;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.StdLib;

namespace MillSceneScreensavers
{
    template<typename Scene>
    std::unique_ptr<ClaFi::PathArt::Scene> makeScene(ClaFi::Dom::Section& views)
    {
        if constexpr (requires { Scene::viewSchema(); })
            Scene::viewSchema().apply(views);
        return std::make_unique<Scene>();
    }

    std::unique_ptr<ClaFi::PathArt::Scene> createScene(ClaFi::Dom::Section& views);
}
