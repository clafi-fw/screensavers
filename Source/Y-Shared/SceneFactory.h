#pragma once

import ClaFi.PathArt.Scene;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.TextEngine.Text;
import ClaFi.StdLib;

namespace ClaFiScreensavers
{
    struct SaverScene
    {
        std::unique_ptr<ClaFi::PathArt::Scene> (*create)();
        ClaFi::Dom::Dt::Section viewSchema;
        ClaFi::Text credit;
    };

    template<typename Scene>
    SaverScene makeScene(ClaFi::Text credit = {})
    {
        SaverScene saver{ []() -> std::unique_ptr<ClaFi::PathArt::Scene> { return std::make_unique<Scene>(); },
            {}, std::move(credit) };
        if constexpr (requires { Scene::viewSchema(); })
            saver.viewSchema = Scene::viewSchema();
        return saver;
    }

    SaverScene sceneDefinition();
}
