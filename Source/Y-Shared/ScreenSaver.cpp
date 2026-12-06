#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>

#include "Frame.h"
#include "Screens.h"

import ClaFi.Platform.Windows;
import ClaFi.Platform.Windows.FormWindow;
import ClaFi.Controls.Panel;
import ClaFi.Core.Foundation;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.UpdateCheck;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Utils;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFiApps.StarterTheme;
import ClaFiApps.GraphicsDetection;

namespace ClaFiScreensavers
{
    int runSettings(ClaFi::WindowApplicationBase&, Settings&, HWND owner);
}

namespace
{
    using namespace ClaFi;
    using namespace ClaFiScreensavers;
    using Clock = std::chrono::steady_clock;

    std::wstring_view resourceString(HINSTANCE instance, UINT id)
    {
        const wchar_t* value{};
        const int length = LoadStringW(instance, id, reinterpret_cast<LPWSTR>(&value), 0);
        return length ? std::wstring_view{ value, static_cast<std::size_t>(length) } : std::wstring_view{};
    }

    Text sceneDescription(HINSTANCE instance, const Text& credit)
    {
        Text description{ resourceString(instance, 2) };
        for (const UINT id : { 4u, 5u }) // Repeat information and optional scene note.
        {
            const auto paragraph = resourceString(instance, id);
            if (!paragraph.empty())
                description << k_endLine << paragraph;
        }
        if (!credit.empty())
            description << k_endLine << credit;
        return description;
    }

    enum class Mode { Settings, Playback, Preview };

    struct Launch
    {
        Mode mode;
        HWND parent{};
    };

    std::optional<Launch> parseLaunch(std::wstring_view command)
    {
        const auto first = command.find_first_not_of(L" \t");
        if (first == command.npos)
            return Launch{ Mode::Settings };
        command = command.substr(first, command.find_last_not_of(L" \t") - first + 1);
        if (command.size() < 2 || (command.front() != L'/' && command.front() != L'-'))
            return {};
        const auto option = std::towlower(command[1]);
        if (option == L's' && command.size() == 2)
            return Launch{ Mode::Playback };
        if (option != L'p' && option != L'c')
            return {};
        command.remove_prefix(2);
        if (command.empty())
            return option == L'c' ? std::optional{ Launch{ Mode::Settings } } : std::nullopt;
        if (command.front() == L':')
            command.remove_prefix(1);
        else if (command.front() != L' ' && command.front() != L'\t')
            return {};
        const auto digits = command.find_first_not_of(L" \t");
        if (digits == command.npos)
            return {};
        UINT_PTR value{};
        for (const wchar_t ch : command.substr(digits))
        {
            if (ch < L'0' || ch > L'9')
                return {};
            const unsigned digit = ch - L'0';
            if (value > (std::numeric_limits<UINT_PTR>::max() - digit) / 10)
                return {};
            value = value * 10 + digit;
        }
        const HWND parent = reinterpret_cast<HWND>(value);
        if (!IsWindow(parent) && (parent || option == L'p'))
            return {};
        return Launch{ option == L'p' ? Mode::Preview : Mode::Settings, parent };
    }

    void drawScaledFrame(PathArt::Scene& scene, Graphics::Canvas& canvas, const FloatRect& bounds,
        double seconds, int scale, std::unique_ptr<Graphics::Canvas>& scaled)
    {
        const IntRect area = bounds.roundedOut();
        const IntSize size{ std::max(1, MulDiv(area.width(), scale, 100)),
            std::max(1, MulDiv(area.height(), scale, 100)) };
        if (!scaled)
            scaled = std::make_unique<Graphics::Canvas>(std::make_unique<Graphics::Cpu::CpuBackend>(size));
        else if (scaled->width() != size.x || scaled->height() != size.y)
            scaled->resize(size);
        if (const auto* bitmap = drawFrame(scene, *scaled, size, seconds))
        {
            canvas.stagingDraw(bounds, [&](const Graphics::PixelView view, const Graphics::Matrix3x2&) {
                const IntRect clip = IntRect::intersection(area, view.clippedBounds().roundedOut());
                if (clip.empty())
                    return;
                std::vector<int> columns(clip.width());
                for (int x = 0; x < clip.width(); ++x)
                    columns[x] = (clip.left + x - area.left) * size.x / area.width();
                for (int y = clip.top; y < clip.bottom; ++y)
                {
                    const auto* source = bitmap->data() + bitmap->stride() * ((y - area.top) * size.y / area.height());
                    auto* row = view.scanLineAbs(static_cast<float>(clip.left), static_cast<float>(y));
                    for (const int column : columns)
                        *row++ = source[column];
                }
            });
        }
    }

    class Playback : public Controls::Panel
    {
    public:
        Playback(const CreateParams& params, Settings& settings, HWND previewParent, UpdateCheck* updates = nullptr)
            : Panel{ params }, m_settings{ settings }, m_parent{ previewParent }, m_updates{ updates }
        {
        }

        ~Playback() override
        {
            stopFrameTimer();
            if (m_window)
            {
                if (m_parent)
                    KillTimer(m_window, k_previewSizeTimer);
                RemoveWindowSubclass(m_window, frameMessage, 1);
            }
        }

        void setScreen(const Screen* screen)
        {
            m_screenSize = screen ? screen->bounds.dimensions() : IntSize{};
            invalidate();
        }

        void start()
        {
            const double fps = m_settings.frameLimit();
            m_window = handle();
            if (!SetWindowSubclass(m_window, frameMessage, 1, reinterpret_cast<DWORD_PTR>(this)))
                throw std::runtime_error("Could not start screen saver playback.");
            if (m_parent && !SetTimer(handle(), k_previewSizeTimer, 250, nullptr))
                throw std::system_error(GetLastError(), std::system_category(), "Could not start the preview size timer");
            if (fps)
            {
                m_interval = TimerTicks{ static_cast<LONGLONG>(std::ceil(10'000'000.0 / fps)) };
                m_deadline = Clock::now();
                m_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                    TIMER_MODIFY_STATE | SYNCHRONIZE);
                if (!m_timer && GetLastError() == ERROR_INVALID_PARAMETER)
                    m_timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_MODIFY_STATE | SYNCHRONIZE);
                if (!m_timer)
                    throw std::system_error(GetLastError(), std::system_category(), "Could not create the frame timer");
                m_frameWait = CreateThreadpoolWait(frameReady, this, nullptr);
                if (!m_frameWait || !scheduleFrame())
                    throw std::system_error(GetLastError(), std::system_category(), "Could not start the frame timer");
            }
            m_unlimited = !fps;
            nextFrame();
            if (m_updates)
            {
                refreshUpdateNotice();
                m_updateConnection = ScopedEventConnection{ m_updates->onChange([this](UpdateCheckEvent&) {
                    refreshUpdateNotice();
                }) };
            }
        }

    private:
        static constexpr UINT_PTR k_previewSizeTimer = 1;
        using TimerTicks = std::chrono::duration<LONGLONG, std::ratio<1, 10'000'000>>;

        static void CALLBACK frameReady(PTP_CALLBACK_INSTANCE, void* data, PTP_WAIT, TP_WAIT_RESULT)
        {
            auto& playback = *static_cast<Playback*>(data);
            playback.m_frameDue.store(true);
            ::InvalidateRect(playback.m_window, nullptr, FALSE);
        }

        void stopFrameTimer()
        {
            if (m_frameWait)
            {
                SetThreadpoolWait(m_frameWait, nullptr, nullptr);
                WaitForThreadpoolWaitCallbacks(m_frameWait, TRUE);
                CloseThreadpoolWait(m_frameWait);
                m_frameWait = nullptr;
            }
            if (m_timer)
            {
                CloseHandle(m_timer);
                m_timer = nullptr;
            }
        }

        bool scheduleFrame()
        {
            const auto now = Clock::now();
            m_deadline += m_interval;
            if (m_deadline <= now)
                m_deadline = now + m_interval;
            LARGE_INTEGER due{};
            due.QuadPart = -std::chrono::ceil<TimerTicks>(m_deadline - now).count();
            if (!SetWaitableTimer(m_timer, &due, 0, nullptr, nullptr, FALSE))
                return false;
            SetThreadpoolWait(m_frameWait, m_timer, nullptr);
            return true;
        }

        static LRESULT CALLBACK frameMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
            UINT_PTR, DWORD_PTR data)
        {
            auto& playback = *reinterpret_cast<Playback*>(data);
            if (message == WM_DESTROY)
            {
                // A preview host in another process can destroy this window while
                // GetMessage is waiting. Wake the form loop so it sees the closed handle.
                playback.stopFrameTimer();
                RemoveWindowSubclass(window, frameMessage, 1);
                playback.m_window = nullptr;
                PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
            }
            if (message == WM_TIMER && wParam == k_previewSizeTimer && playback.m_parent)
            {
                playback.fitPreview();
                return 0;
            }
            if (message == WM_PAINT && playback.m_frameDue.exchange(false))
            {
                playback.nextFrame();
                const LRESULT result = DefSubclassProc(window, message, wParam, lParam);
                if (!playback.scheduleFrame())
                    PostMessageW(window, WM_CLOSE, 0, 0);
                return result;
            }
            if (message != WM_PAINT || !playback.m_unlimited || !playback.m_screenSize.x)
                return DefSubclassProc(window, message, wParam, lParam);
            const LRESULT result = DefSubclassProc(window, message, wParam, lParam);
            // Windows dispatches input ahead of WM_PAINT. Unlimited playback asks for the
            // next frame here so both input and the compositor can set the pace.
            playback.nextFrame();
            InvalidateRect(window, nullptr, FALSE);
            // Continuous WM_PAINT outranks WM_TIMER. Queue a due timer so the message loop
            // can deliver the update check's reply between frames.
            MSG timer;
            PeekMessageW(&timer, nullptr, WM_TIMER, WM_TIMER, PM_NOREMOVE);
            return result;
        }

        HWND handle() const
        {
            return static_cast<PlatformImplementation::Windows::FormWindow&>(form().window()).handle();
        }

        void fitPreview()
        {
            RECT bounds{};
            if (GetParent(handle()) != m_parent || !GetClientRect(m_parent, &bounds))
            {
                PostMessageW(handle(), WM_CLOSE, 0, 0);
                return;
            }
            const IntSize size{ bounds.right, bounds.bottom };
            if (size != m_previewSize
                && SetWindowPos(handle(), nullptr, 0, 0, size.x, size.y, SWP_NOZORDER | SWP_NOACTIVATE))
                m_previewSize = size;
        }

        void nextFrame()
        {
            if (m_parent)
                fitPreview();
            if (m_screenSize.x)
                invalidate();
        }

        void paintSurface(PaintEvent& event) override
        {
            auto& canvas = event.canvas();
            auto bounds = event.controlBounds();
            if (bounds.empty())
                return;
            if (!m_screenSize.x || m_parent)
            {
                canvas.fillRectangle(bounds, Color{0, 0, 0});
                if (!m_screenSize.x)
                    return;
                bounds = bounds.fitRect(static_cast<float>(m_screenSize.x), static_cast<float>(m_screenSize.y));
            }
            const double seconds = std::chrono::duration<double>(Clock::now() - m_start).count();
            const bool gpu = canvas.backend()->type() != Graphics::BackendType::Cpu;
            if (gpu && !canvas.backend()->getNativeRenderTarget())
            {
                appContext().backendChoice()->set(BackendChoice::Cpu);
                return;
            }
            const int scale = gpu || m_parent ? 100 : appContext().renderScalePercent();
            if (scale == 100)
            {
                if (m_parent)
                    canvas.pushClip(bounds);
                drawScene(*m_settings.scene, canvas, bounds, seconds);
                if (m_parent)
                    canvas.popClip();
                return;
            }

            drawScaledFrame(*m_settings.scene, canvas, bounds, seconds, scale, m_scaled);
        }

        void refreshUpdateNotice()
        {
            if (!m_updates->newerVersion().empty())
                m_notice = Text{ StyledText{ TextStyles::Body, ColoredText{ Color{255, 255, 255},
                    m_settings.scene->name(), L" ", m_updates->newerVersion(),
                    L" is available.\nLink in Settings \u2192 Information." } } };
            else if (m_updates->state() == UpdateState::Latest)
                m_notice = {};
            invalidate();
        }

        void paintOverlay(PaintEvent& event) override
        {
            if (!m_screenSize.x || m_notice.empty())
                return;
            auto area = event.controlBounds();
            const float margin = event.scale(12);
            const float padding = event.scale(4);
            area.inflate(-margin);
            if (area.width() <= 2 * padding || area.height() <= 2 * padding)
                return;
            const auto size = textEngine().measureText(event.formContext(), m_notice,
                MaxSize{area.width() - 2 * padding, area.height() - 2 * padding});
            area.left = area.right - size.x - 2 * padding;
            area.top = area.bottom - size.y - 2 * padding;
            event.canvas().fillRectangle(area, Color{0, 0, 0, 140});
            area.inflate(-padding);
            textEngine().drawText(event.controlContext(), area, m_notice,
                {VerticalTextAnchor::Top, HorizontalTextAnchor::Left});
        }

        Settings& m_settings;
        HWND m_parent;
        UpdateCheck* m_updates;
        Text m_notice;
        ScopedEventConnection m_updateConnection;
        IntSize m_previewSize{};
        IntSize m_screenSize{};
        std::unique_ptr<Graphics::Canvas> m_scaled;
        Clock::time_point m_start{ Clock::now() };
        HANDLE m_timer{};
        PTP_WAIT m_frameWait{};
        HWND m_window{};
        std::atomic_bool m_frameDue{};
        TimerTicks m_interval{};
        Clock::time_point m_deadline{};
        bool m_unlimited{};
    };

    struct PlaybackInput
    {
        HWND sceneWindow;
        POINT origin;
        RECT screenBounds{};
        bool measuring{};
    };

    LRESULT CALLBACK saverInput(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR, DWORD_PTR data)
    {
        const auto& input = *reinterpret_cast<const PlaybackInput*>(data);
        // A mouse move cancels normal saver playback. A benchmark output can receive a
        // mouse move as soon as it appears under the pointer.
        if (input.measuring && (message == WM_MOUSEMOVE || message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL))
            return DefSubclassProc(window, message, wParam, lParam);
        switch (message)
        {
        case WM_DPICHANGED:
            // Let the form update its DPI while keeping the assigned monitor's physical bounds.
            if (window == input.sceneWindow && !IsRectEmpty(&input.screenBounds))
            {
                RECT bounds = input.screenBounds;
                return DefSubclassProc(window, message, wParam, reinterpret_cast<LPARAM>(&bounds));
            }
            break;
        case WM_MOUSEACTIVATE:
            if (window != input.sceneWindow)
                return MA_NOACTIVATE;
            break;
        case WM_CLOSE:
            if (window != input.sceneWindow)
            {
                PostMessageW(input.sceneWindow, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        case WM_SETCURSOR:
            SetCursor(nullptr);
            return TRUE;
        case WM_MOUSEMOVE:
        {
            POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ClientToScreen(window, &point);
            if (point.x == input.origin.x && point.y == input.origin.y)
                break;
        }
            [[fallthrough]];
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_LBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_XBUTTONDOWN:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            PostMessageW(input.sceneWindow, WM_CLOSE, 0, 0);
            return 0;
        case WM_ACTIVATEAPP:
            if (window == input.sceneWindow && !wParam)
                PostMessageW(window, WM_CLOSE, 0, 0);
            break;
        case WM_ACTIVATE:
            if (window == input.sceneWindow && LOWORD(wParam) == WA_INACTIVE)
                PostMessageW(window, WM_CLOSE, 0, 0);
            break;
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }

    struct OutputWindow
    {
        explicit OutputWindow(PlaybackInput& source) : input{ source } {}
        PlaybackInput& input;
        HWND window{};
        HTHUMBNAIL mirror{};
        ~OutputWindow()
        {
            if (mirror)
                DwmUnregisterThumbnail(mirror);
            if (window)
                DestroyWindow(window);
        }

        static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
            UINT_PTR id, DWORD_PTR data)
        {
            auto& output = *reinterpret_cast<OutputWindow*>(data);
            // Destroying the full-screen owner also destroys its outputs. The handle can
            // already belong to another window when the measurement returns.
            if (message == WM_NCDESTROY)
                output.window = nullptr;
            return saverInput(window, message, wParam, lParam, id, reinterpret_cast<DWORD_PTR>(&output.input));
        }
    };

    void addOutput(std::vector<std::unique_ptr<OutputWindow>>& outputs, PlaybackInput& input,
        const Screen& screen, const Screen* mirror)
    {
        static const ATOM windowClass = [] {
            WNDCLASSW cls{};
            cls.lpfnWndProc = DefWindowProcW;
            cls.hInstance = GetModuleHandleW(nullptr);
            cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
            cls.lpszClassName = L"ClaFiScreenSaverOutput";
            return RegisterClassW(&cls);
        }();
        if (!windowClass)
            throw std::runtime_error("Could not register the screen saver output window.");
        auto output = std::make_unique<OutputWindow>(input);
        const auto& r = screen.bounds;
        output->window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
            MAKEINTATOM(windowClass), L"", WS_POPUP, r.left, r.top, r.width(), r.height(),
            input.sceneWindow, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!output->window)
            throw std::system_error(GetLastError(), std::system_category(), "Could not create a screen saver window");
        if (!SetWindowSubclass(output->window, OutputWindow::windowProc, 1, reinterpret_cast<DWORD_PTR>(output.get())))
            throw std::runtime_error("Could not enable screen saver input.");
        if (mirror)
        {
            HRESULT hr = DwmRegisterThumbnail(output->window, input.sceneWindow, &output->mirror);
            if (SUCCEEDED(hr))
            {
                const auto fit = FloatRect{0, 0, static_cast<float>(r.width()), static_cast<float>(r.height())}
                    .fitRect(static_cast<float>(mirror->bounds.width()), static_cast<float>(mirror->bounds.height())).roundedOut();
                DWM_THUMBNAIL_PROPERTIES props{};
                props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_SOURCECLIENTAREAONLY;
                props.rcDestination = {fit.left, fit.top, fit.right, fit.bottom};
                props.fVisible = TRUE;
                props.fSourceClientAreaOnly = TRUE;
                hr = DwmUpdateThumbnailProperties(output->mirror, &props);
            }
            if (FAILED(hr))
                throw std::system_error(hr, std::system_category(), "Could not mirror the screen saver");
        }
        if (!input.measuring)
            ShowWindow(output->window, SW_SHOWNOACTIVATE);
        outputs.push_back(std::move(output));
    }

    int runPlayback(AppContext& context, Settings& settings, HWND parent, Control* owner = nullptr,
        UpdateCheck* updates = nullptr)
    {
        PlaybackInput input{};
        Form<Playback> form{ context, parent ? WindowRole::Menu : WindowRole::Dialog,
            owner, settings, parent, updates };
        const HWND window = static_cast<PlatformImplementation::Windows::FormWindow&>(form.window()).handle();
        input.sceneWindow = window;
        GetCursorPos(&input.origin);
        if (parent)
        {
            SetWindowLongPtrW(window, GWL_STYLE, WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS);
            SetLastError(ERROR_SUCCESS);
            if (!SetParent(window, parent) && GetLastError() != ERROR_SUCCESS)
                throw std::system_error(GetLastError(), std::system_category(), "Could not attach the screen saver preview");
        }
        Screens screens;
        std::vector<std::unique_ptr<OutputWindow>> outputs;
        const auto placeOutputs = [&](const Screens& connected, const Screen* sceneScreen) {
            if (!connected.empty())
            {
                const auto& host = sceneScreen ? *sceneScreen : connected.front();
                const auto& r = host.bounds;
                input.screenBounds = {r.left, r.top, r.right, r.bottom};
                if (!SetWindowPos(window, HWND_TOPMOST, r.left, r.top, r.width(), r.height(), SWP_NOACTIVATE | SWP_NOOWNERZORDER))
                    throw std::system_error(GetLastError(), std::system_category(), "Could not position the screen saver");
                std::vector<std::unique_ptr<OutputWindow>> next;
                for (const auto& screen : connected)
                    if (&screen != &host)
                        addOutput(next, input, screen, settings.selectedScreen.empty() ? sceneScreen : nullptr);
                outputs.swap(next);
            }
            else
                outputs.clear();
        };
        const auto refresh = [&] {
            Screens connected = connectedScreens();
            if (screens != connected)
            {
                const Screen* sceneScreen = playbackScreen(connected, settings.selectedScreen);
                form.setScreen(sceneScreen);
                if (form.isFullscreen())
                    placeOutputs(connected, sceneScreen);
                screens = std::move(connected);
            }
        };
        ScreenWatcher watch{window, refresh};
        // Showing and entering fullscreen can both paint synchronously.
        refresh();
        form.show();
        if (parent)
        {
            form.window().setFrame({});
        }
        else
        {
            const Screen* sceneScreen = playbackScreen(screens, settings.selectedScreen);
            if (!screens.empty())
            {
                const IntRect& bounds = sceneScreen ? sceneScreen->bounds : screens.front().bounds;
                const POINT center{ std::midpoint(bounds.left, bounds.right), std::midpoint(bounds.top, bounds.bottom) };
                if (MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST) != MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST)
                    && !SetWindowPos(window, nullptr, center.x, center.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE))
                    throw std::system_error(GetLastError(), std::system_category(), "Could not move the screen saver to its display");
            }
            form.setFullscreen(true);
            if (!form.isFullscreen())
                throw std::runtime_error("Could not switch the screen saver to full screen.");
            if (!SetWindowSubclass(window, saverInput, 1, reinterpret_cast<DWORD_PTR>(&input)))
                throw std::runtime_error("Could not enable full-screen input.");
            placeOutputs(screens, sceneScreen);
            SetForegroundWindow(window);
            SetCursor(nullptr);
        }
        form.start();
        if (updates && !parent && !owner)
            updates->startIfDue();
        return form.execute();
    }
}

namespace ClaFiScreensavers
{
    void detectPlaybackGraphics(ClaFi::Control& owner, Settings& settings)
    {
        PlaybackInput input{ .measuring = true };
        std::vector<std::unique_ptr<OutputWindow>> outputs;
        std::unique_ptr<Graphics::Canvas> scaled;
        const auto place = [&](FormBase& test) {
            const Screens screens = connectedScreens();
            const Screen* screen = playbackScreen(screens, settings.selectedScreen);
            if (!screen)
                throw std::runtime_error("The selected playback display is disconnected.");
            const HWND window = static_cast<PlatformImplementation::Windows::FormWindow&>(test.window()).handle();
            input.sceneWindow = window;
            GetCursorPos(&input.origin);
            const IntRect bounds = screen->bounds;
            if (!SetWindowPos(window, nullptr, std::midpoint(bounds.left, bounds.right),
                std::midpoint(bounds.top, bounds.bottom), 1, 1, SWP_NOZORDER | SWP_NOACTIVATE))
                throw std::system_error(GetLastError(), std::system_category(), "Could not select the playback display");
            test.setFullscreen(true);
            for (const Screen& other : screens)
            {
                if (&other != screen)
                    addOutput(outputs, input, other, settings.selectedScreen.empty() ? screen : nullptr);
            }
        };
        ClaFiApps::detectGraphicsSettings(owner, *settings.scene, [&](PathArt::Scene& scene, Graphics::Canvas& canvas, const FloatRect& bounds,
            int scale, double seconds) {
            if (scale == 100)
                drawScene(scene, canvas, bounds, seconds);
            else
                drawScaledFrame(scene, canvas, bounds, seconds, scale, scaled);
        }, place, [&outputs] { outputs.clear(); }, [&outputs] {
            for (const auto& output : outputs)
                ShowWindow(output->window, SW_SHOWNOACTIVATE);
        });
    }

    void previewPlayback(ClaFi::Control& owner, Settings& settings)
    {
        runPlayback(owner.appContext(), settings, nullptr, &owner, &owner.appContext().updateCheck());
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command, int)
{
    const auto launch = parseLaunch(command);
    if (!launch)
        return 1;
    try
    {
        auto saver = sceneDefinition();
        const auto name = resourceString(instance, 3);
        const auto version = resourceString(instance, 6);
        const auto tagPrefix = resourceString(instance, 7);
        if (name.empty() || version.empty() || tagPrefix.empty())
            return 1;
        const UpdateSource source{ L"clafi-fw/screensavers", tagPrefix, L"PlaybackUpdate.cfg" };
        const ApplicationProperties properties{
            .name = Text{ name }, .publisher = L"ClaFi Screensavers",
            .description = sceneDescription(instance, saver.credit),
            .version = version,
            .updates = source,
            .defaultTheme = { L"Default", ClaFiApps::starterTheme() }, .offersRenderScale = true,
            .defaults = { .backend = BackendChoice::Cpu, .renderScalePercent = 50, .frameLimit = 0 },
            .checkForUpdatesAtStartup = false
        };
        Win32Application app{ { instance }, properties, Settings::schema(saver) };
        // Suppress the framework's exit save. A preview can outlive a settings dialog,
        // and only the dialog's OK button commits changes.
        app.context().setConfigFolderExists(false);
        Settings settings{ app, saver.create() };
        if (launch->mode == Mode::Preview)
            return runPlayback(app.context(), settings, launch->parent);

        if (launch->mode == Mode::Settings)
            return runSettings(app, settings, launch->parent);
        return runPlayback(app.context(), settings, nullptr, nullptr, &app.context().updateCheck());
    }
    catch (const std::exception& error)
    {
        if (launch->mode == Mode::Settings)
            MessageBoxA(launch->parent, error.what(), "Screen Saver Settings", MB_OK | MB_ICONERROR);
        return 1;
    }
}
