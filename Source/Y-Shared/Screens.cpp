#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "Screens.h"
#include <commctrl.h>
#include <dbt.h>
#include <cwchar>
#include <initguid.h>
#include <ntddvdeo.h>

namespace ClaFiScreensavers
{
    namespace
    {
        constexpr UINT k_refreshScreens = WM_APP + 0x121;

        struct MonitorEnumeration
        {
            Screens screens;
            std::exception_ptr error;
        };

        void appendMonitor(HMONITOR monitor, Screens& screens)
        {
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            if (!GetMonitorInfoW(monitor, &info))
                return;
            std::wstring id = info.szDevice;
            DISPLAY_DEVICEW device{};
            device.cb = sizeof(device);
            for (DWORD i = 0; EnumDisplayDevicesW(info.szDevice, i, &device, EDD_GET_DEVICE_INTERFACE_NAME); ++i)
                if ((device.StateFlags & DISPLAY_DEVICE_ACTIVE) && device.DeviceID[0])
                {
                    id = device.DeviceID;
                    break;
                }
            const RECT& r = info.rcMonitor;
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            const double refresh = EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode)
                && mode.dmDisplayFrequency > 1 ? static_cast<double>(mode.dmDisplayFrequency) : 0.0;
            screens.push_back({ std::move(id), {}, {},
                { r.left, r.top, r.right, r.bottom }, (info.dwFlags & MONITORINFOF_PRIMARY) != 0, refresh });
        }

        void readDisplayModes(Screens& screens)
        {
            std::vector<DISPLAYCONFIG_PATH_INFO> paths;
            std::vector<DISPLAYCONFIG_MODE_INFO> modes;
            UINT32 pathCount{}, modeCount{};
            LONG status;
            do
            {
                if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS || !pathCount)
                    return;
                paths.resize(pathCount);
                modes.resize(modeCount);
                status = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr);
            } while (status == ERROR_INSUFFICIENT_BUFFER);
            if (status != ERROR_SUCCESS)
                return;

            paths.resize(pathCount);
            for (const auto& path : paths)
            {
                DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
                target.header = { DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target), path.targetInfo.adapterId, path.targetInfo.id };
                if (DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS)
                    continue;
                const auto screen = std::ranges::find_if(screens, [&](const Screen& item) {
                    return CompareStringOrdinal(item.id.c_str(), -1, target.monitorDevicePath, -1, TRUE) == CSTR_EQUAL;
                });
                if (screen == screens.end())
                    continue;
                screen->model = target.monitorFriendlyDeviceName;
                auto rate = path.targetInfo.refreshRate;
                const auto index = path.targetInfo.modeInfoIdx;
                if ((!rate.Numerator || !rate.Denominator) && index < modeCount
                    && modes[index].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET)
                    rate = modes[index].targetMode.targetVideoSignalInfo.vSyncFreq;
                if (rate.Numerator && rate.Denominator)
                    screen->refreshHz = static_cast<double>(rate.Numerator) / rate.Denominator;
            }
        }

        BOOL CALLBACK collectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
        {
            auto& enumeration = *reinterpret_cast<MonitorEnumeration*>(data);
            try
            {
                appendMonitor(monitor, enumeration.screens);
                return TRUE;
            }
            catch (...)
            {
                enumeration.error = std::current_exception();
                return FALSE;
            }
        }
    }

    Screens connectedScreens()
    {
        MonitorEnumeration enumeration;
        if (!EnumDisplayMonitors(nullptr, nullptr, collectMonitor, reinterpret_cast<LPARAM>(&enumeration)))
        {
            if (enumeration.error)
                std::rethrow_exception(enumeration.error);
            throw std::system_error(GetLastError(), std::system_category(), "Could not enumerate displays");
        }
        std::ranges::sort(enumeration.screens, [](const Screen& a, const Screen& b) {
            return std::tie(a.bounds.left, a.bounds.top, a.id) < std::tie(b.bounds.left, b.bounds.top, b.id);
        });
        for (std::size_t index = 0; index != enumeration.screens.size(); ++index)
        {
            enumeration.screens[index].number = std::to_wstring(index + 1);
        }
        readDisplayModes(enumeration.screens);
        return std::move(enumeration.screens);
    }

    const Screen* playbackScreen(const Screens& screens, std::wstring_view selected)
    {
        const auto it = selected.empty() ? std::ranges::find(screens, true, &Screen::primary)
                                         : std::ranges::find(screens, selected, &Screen::id);
        return it == screens.end() ? nullptr : &*it;
    }

    ScreenWatcher::ScreenWatcher(HWND window, std::function<void()> changed)
        : m_window{ window }, m_changed{ std::move(changed) }
    {
        // Windows sends display broadcasts to top-level windows. The Control Panel preview is a child.
        if (GetWindowLongPtrW(window, GWL_STYLE) & WS_CHILD)
        {
            m_broadcastWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", nullptr,
                WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
            if (!m_broadcastWindow)
                throw std::system_error(GetLastError(), std::system_category(), "Could not create the display observer");
            m_window = m_broadcastWindow;
        }
        if (!SetWindowSubclass(m_window, windowMessage, reinterpret_cast<UINT_PTR>(this), reinterpret_cast<DWORD_PTR>(this)))
        {
            if (m_broadcastWindow)
                DestroyWindow(m_broadcastWindow);
            throw std::runtime_error("Could not observe display changes.");
        }
        DEV_BROADCAST_DEVICEINTERFACE_W filter{};
        filter.dbcc_size = sizeof(filter);
        filter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        filter.dbcc_classguid = GUID_DEVINTERFACE_MONITOR;
        m_notification = RegisterDeviceNotificationW(m_window, &filter, DEVICE_NOTIFY_WINDOW_HANDLE);
        if (!m_notification)
            OutputDebugStringW(L"[Screen saver] Monitor device notification registration failed.\n");
    }

    ScreenWatcher::~ScreenWatcher()
    {
        if (m_notification)
            UnregisterDeviceNotification(m_notification);
        if (m_window)
            RemoveWindowSubclass(m_window, windowMessage, reinterpret_cast<UINT_PTR>(this));
        if (m_broadcastWindow)
            DestroyWindow(m_broadcastWindow);
    }

    LRESULT CALLBACK ScreenWatcher::windowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR data)
    {
        auto& self = *reinterpret_cast<ScreenWatcher*>(data);
        if (message == WM_DISPLAYCHANGE || message == WM_DEVICECHANGE)
        {
            wchar_t line[160]{};
            if (message == WM_DISPLAYCHANGE)
                swprintf_s(line, L"[Screen saver] WM_DISPLAYCHANGE %u x %u, %u bpp\n",
                    LOWORD(lParam), HIWORD(lParam), static_cast<unsigned>(wParam));
            else
                swprintf_s(line, L"[Screen saver] WM_DEVICECHANGE event=0x%04X\n", static_cast<unsigned>(wParam));
            OutputDebugStringW(line);
            if (!self.m_pending)
                self.m_pending = PostMessageW(window, k_refreshScreens, 0, 0) != FALSE;
        }
        else if (message == k_refreshScreens)
        {
            self.m_pending = false;
            try { self.m_changed(); }
            catch (const std::exception& error)
            {
                OutputDebugStringA(error.what());
                OutputDebugStringA("\n");
            }
            return 0;
        }
        else if (message == WM_NCDESTROY)
        {
            self.m_window = nullptr;
            self.m_broadcastWindow = nullptr;
            RemoveWindowSubclass(window, windowMessage, subclass);
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }
}
