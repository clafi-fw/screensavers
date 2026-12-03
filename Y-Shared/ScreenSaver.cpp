#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <scrnsave.h>

#include "Frame.h"

import ClaFi.Platform.Windows.Window;
import ClaFi.Platform.Windows.Composition;
import ClaFi.Platform.Windows.D2D;
import ClaFi.Core.System.Animation;

namespace ClaFiScreensavers
{
    int runSettings(HWND owner);
}

namespace
{
    using namespace ClaFi;
    using Clock = std::chrono::steady_clock;
    constexpr UINT_PTR k_frameTimer = 1;
    using namespace ClaFiScreensavers;
    namespace Windows = ClaFi::PlatformImplementation::Windows;

    class GpuSurface
    {
    public:
        GpuSurface(HWND host, IntSize size)
            : m_window{ manager(), WindowRole::Menu, host }, m_presenter{ m_window.handle() },
              m_canvas{ std::make_unique<Windows::Direct2DBackend>(m_window, size) }
        {
            // The disabled child leaves dismissal and focus with the Windows screen saver host.
            SetWindowLongPtrW(m_window.handle(), GWL_STYLE, WS_CHILD | WS_DISABLED);
            SetLastError(ERROR_SUCCESS);
            if (!SetParent(m_window.handle(), host) && GetLastError() != ERROR_SUCCESS)
                throw std::runtime_error("Could not attach the display surface.");
        }

        bool paint(Settings& settings, IntSize size, double seconds)
        {
            if (size != m_size)
            {
                if (!SetWindowPos(m_window.handle(), HWND_TOP, 0, 0, size.x, size.y,
                    SWP_NOACTIVATE | SWP_FRAMECHANGED))
                    return false;
                m_presenter.resize(size);
                m_canvas.resize(size);
                m_size = size;
            }
            if (!m_presenter.renderSurface(size))
                return false;
            drawFrame(settings, m_canvas, &m_presenter, size, seconds);
            if (!m_canvas.backend()->getNativeRenderTarget() ||
                !m_presenter.presentSurface({ 0, 0, size.x, size.y }, {}))
                return false;
            if (!IsWindowVisible(m_window.handle()))
                ShowWindow(m_window.handle(), SW_SHOWNA);
            return true;
        }

    private:
        static Windows::WindowsManager& manager()
        {
            static Windows::WindowsManager instance{ GetModuleHandleW(nullptr) };
            return instance;
        }
        Windows::Window m_window;
        Windows::CompositionPresenter m_presenter;
        Graphics::Canvas m_canvas;
        IntSize m_size{};
    };

    class Animation
    {
    public:
        explicit Animation(HWND window) : m_window{ window } {}
        unsigned interval() const { return m_settings.frameInterval(); }

        void paint(HDC dc, int width, int height)
        {
            if (width <= 0 || height <= 0)
                return;
            const std::chrono::duration<double> elapsed = Clock::now() - m_start;
            const double sceneSeconds = elapsed.count();
            if (m_settings.useGpu() && !m_gpuFailed)
            {
                try
                {
                    if (!m_gpu)
                        m_gpu = std::make_unique<GpuSurface>(m_window, IntSize{ width, height });
                    if (m_gpu->paint(m_settings, { width, height }, sceneSeconds))
                        return;
                }
                catch (const std::exception&)
                {
                    // A device can disappear while a scene is being drawn.
                }
                m_gpu.reset();
                m_gpuFailed = true;
            }
            const int scale = fChildPreview ? 100 : m_settings.scalePercent();
            const IntSize size{ std::max(1, MulDiv(width, scale, 100)),
                std::max(1, MulDiv(height, scale, 100)) };
            if (!m_cpu)
                m_cpu = std::make_unique<Graphics::Canvas>(std::make_unique<Graphics::Cpu::CpuBackend>(size));
            else if (size.x != m_cpu->width() || size.y != m_cpu->height())
                m_cpu->resize(size);
            const auto* bitmap = drawFrame(m_settings, *m_cpu, nullptr, size, sceneSeconds);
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
        HWND m_window;
        Settings m_settings;
        std::unique_ptr<GpuSurface> m_gpu;
        std::unique_ptr<Graphics::Canvas> m_cpu;
        bool m_gpuFailed{};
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
            auto state = std::make_unique<Animation>(window);
            if (state->interval() && !SetTimer(window, k_frameTimer, state->interval(), nullptr))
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
        if (animation && !animation->interval())
            InvalidateRect(window, nullptr, FALSE);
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

BOOL WINAPI ScreenSaverConfigureDialog(HWND dialog, UINT message, WPARAM, LPARAM)
{
    if (message != WM_INITDIALOG)
        return FALSE;
    int result = IDCANCEL;
    try
    {
        result = ClaFiScreensavers::runSettings(dialog);
    }
    catch (const std::exception& error)
    {
        MessageBoxA(dialog, error.what(), "Screen Saver Settings", MB_OK | MB_ICONERROR);
    }
    EndDialog(dialog, result);
    return TRUE;
}

BOOL WINAPI RegisterDialogClasses(HANDLE)
{
    return TRUE;
}
