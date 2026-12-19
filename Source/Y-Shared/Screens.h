#pragma once

import ClaFi.Platform.Windows.FormWindow;
import ClaFi.StdLib;

namespace ClaFiScreensavers
{
    using Screen = ClaFi::PlatformImplementation::Windows::DisplayInfo;
    using Screens = ClaFi::PlatformImplementation::Windows::Displays;
    using ClaFi::PlatformImplementation::Windows::connectedDisplays;

    const Screen* playbackScreen(const Screens&, std::wstring_view selected);
}
