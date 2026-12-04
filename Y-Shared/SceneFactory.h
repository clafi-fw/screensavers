#pragma once

import ClaFi.PathArt.Scene;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.StdLib;

namespace ClaFiScreensavers
{
    struct SaverScene
    {
        std::unique_ptr<ClaFi::PathArt::Scene> (*create)();
        ClaFi::Dom::Dt::Section viewSchema;
    };

    template<typename Scene>
    SaverScene makeScene()
    {
        SaverScene saver{ []() -> std::unique_ptr<ClaFi::PathArt::Scene> { return std::make_unique<Scene>(); }, {} };
        if constexpr (requires { Scene::viewSchema(); })
            saver.viewSchema = Scene::viewSchema();
        return saver;
    }

    SaverScene sceneDefinition();
}
