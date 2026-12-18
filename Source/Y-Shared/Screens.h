#pragma once

#include <windows.h>
import ClaFi.Platform.Windows.FormWindow;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFiScreensavers
{
    using Screen = ClaFi::PlatformImplementation::Windows::DisplayInfo;
    using Screens = ClaFi::PlatformImplementation::Windows::Displays;
    using ClaFi::PlatformImplementation::Windows::connectedDisplays;

    const Screen* playbackScreen(const Screens&, std::wstring_view selected);

    // Both the settings dialog and full-screen playback follow Windows display broadcasts.
    class ScreenWatcher
    {
    public:
        ScreenWatcher(HWND, std::function<void()> changed);
        ~ScreenWatcher();
        ScreenWatcher(const ScreenWatcher&) = delete;
    private:
        static LRESULT CALLBACK windowMessage(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
        HWND m_window;
        HWND m_broadcastWindow{};
        HDEVNOTIFY m_notification{};
        std::function<void()> m_changed;
        bool m_pending{};
    };
}
