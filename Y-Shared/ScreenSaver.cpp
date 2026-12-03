#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <scrnsave.h>

#include "Resource.h"
#include "SceneFactory.h"

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.UiTypes;

namespace
{
    using namespace ClaFi;
    using Clock = std::chrono::steady_clock;
    constexpr UINT_PTR k_frameTimer = 1;
    constexpr UINT k_frameIntervalMs = 33;

    std::wstring settingsKey()
    {
        wchar_t title[APPNAMEBUFFERLEN]{};
        LoadStringW(GetModuleHandleW(nullptr), IDS_DESCRIPTION, title, APPNAMEBUFFERLEN);
        return std::wstring{ L"Software\\MillScene Screensavers\\" } + title;
    }

    bool fullResolution()
    {
        DWORD value{};
        DWORD bytes = sizeof(value);
        return RegGetValueW(HKEY_CURRENT_USER, settingsKey().c_str(), L"FullResolution",
            RRF_RT_REG_DWORD, nullptr, &value, &bytes) == ERROR_SUCCESS && value == 1;
    }

    class Animation
    {
    public:
        explicit Animation(bool nativeResolution)
            : m_divisor{ nativeResolution ? 1 : 2 }
        {
            if (m_scene->offersThemes())
                m_scene->wearTheme(0);
        }

        void paint(HDC dc, int width, int height)
        {
            if (width <= 0 || height <= 0)
                return;
            const IntSize size{ std::max(1, width / m_divisor), std::max(1, height / m_divisor) };
            const FloatRect bounds{ 0, 0, static_cast<float>(size.x), static_cast<float>(size.y) };
            if (!m_canvas || size != m_size)
            {
                if (m_canvas)
                    m_canvas->resize(size);
                else
                    m_canvas = std::make_unique<Graphics::Canvas>(
                        std::make_unique<Graphics::Cpu::CpuBackend>(size));
                m_scene->prepare({ bounds, m_canvas->transform(), Graphics::BackendType::Cpu });
                m_size = size;
            }

            const std::chrono::duration<double> elapsed = Clock::now() - m_start;
            const double cycles = elapsed / m_scene->cycleDuration();
            const auto whole = static_cast<std::int64_t>(cycles);
            const PathArt::SceneTime time{ static_cast<float>(cycles - whole), whole };
            const IntRect frame{ 0, 0, size.x, size.y };
            Graphics::Bitmap* bitmap = nullptr;
            m_scene->animationTick();
            m_canvas->beginPaint(nullptr, frame);
            m_scene->draw(*m_canvas, bounds, time);
            m_canvas->endPaint(nullptr, frame, bitmap);
            if (!bitmap)
                return;

            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = size.x;
            info.bmiHeader.biHeight = -size.y;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            StretchDIBits(dc, 0, 0, width, height, 0, 0, size.x, size.y,
                bitmap->data(), &info, DIB_RGB_COLORS, SRCCOPY);
        }

    private:
        std::unique_ptr<PathArt::Scene> m_scene{ MillSceneScreensavers::createScene() };
        std::unique_ptr<Graphics::Canvas> m_canvas;
        IntSize m_size{};
        int m_divisor;
        Clock::time_point m_start{ Clock::now() };
    };
}

LRESULT WINAPI ScreenSaverProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto* animation = reinterpret_cast<Animation*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message)
    {
    case WM_CREATE:
        try
        {
            // ScreenSaverProc supplies the frame clock for every scene in this process.
            ClaFi::AnimationController::usePlatformTimer(false);
            auto state = std::make_unique<Animation>(fChildPreview || fullResolution());
            if (!SetTimer(window, k_frameTimer, k_frameIntervalMs, nullptr))
                return -1;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state.release()));
        }
        catch (const std::exception&)
        {
            return -1;
        }
        return 0;
    case WM_TIMER:
        if (wParam == k_frameTimer)
        {
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        RECT area{};
        GetClientRect(window, &area);
        try
        {
            if (dc && animation)
                animation->paint(dc, area.right, area.bottom);
        }
        catch (const std::exception&)
        {
            PostMessageW(window, WM_CLOSE, 0, 0);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(window, k_frameTimer);
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        delete animation;
        break;
    }
    return DefScreenSaverProc(window, message, wParam, lParam);
}

BOOL WINAPI ScreenSaverConfigureDialog(HWND dialog, UINT message, WPARAM wParam, LPARAM)
{
    if (message == WM_INITDIALOG)
    {
        CheckDlgButton(dialog, IDC_FULL_RESOLUTION, fullResolution() ? BST_CHECKED : BST_UNCHECKED);
        return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wParam) == IDOK)
    {
        const DWORD value = IsDlgButtonChecked(dialog, IDC_FULL_RESOLUTION) == BST_CHECKED;
        if (RegSetKeyValueW(HKEY_CURRENT_USER, settingsKey().c_str(), L"FullResolution",
            REG_DWORD, &value, sizeof(value)) != ERROR_SUCCESS)
        {
            MessageBoxW(dialog, L"Windows could not save the render resolution.", L"Screen Saver Settings",
                MB_OK | MB_ICONERROR);
            return TRUE;
        }
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    if (message == WM_CLOSE || (message == WM_COMMAND && LOWORD(wParam) == IDCANCEL))
    {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI RegisterDialogClasses(HANDLE)
{
    return TRUE;
}
