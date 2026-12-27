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
import ClaFi.Platform.Windows.Window;
import ClaFi.Controls.Panel;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.Foundation;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.UpdateCheck;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFiApps.StarterTheme;
import ClaFiApps.GraphicsDetection;
import ClaFiApps.PlaybackClock;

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
        trim(command);
        if (command.empty())
            return Launch{ Mode::Settings };
        if (command.size() < 2 || (command.front() != L'/' && command.front() != L'-'))
            return {};
        const auto option = lowerUnit(command[1]);
        if (option == L's' && command.size() == 2)
            return Launch{ Mode::Playback };
        if (option != L'p' && option != L'c')
            return {};
        command.remove_prefix(2);
        if (command.empty())
            return option == L'c' ? std::optional{ Launch{ Mode::Settings } } : std::nullopt;
        if (command.front() == L':')
            command.remove_prefix(1);
        else if (!isHorizontalBlank(command.front()))
            return {};
        trimLeft(command);
        const std::optional<UINT_PTR> value = parseNumber<UINT_PTR>(command);
        if (!value)
            return {};
        const HWND parent = reinterpret_cast<HWND>(*value);
        if (!IsWindow(parent) && (parent || option == L'p'))
            return {};
        return Launch{ option == L'p' ? Mode::Preview : Mode::Settings, parent };
    }

    void drawPlaybackFrame(PathArt::Scene& scene, Graphics::Canvas& canvas, const FloatRect& bounds,
        double seconds, int scale, std::unique_ptr<Graphics::Canvas>& scaled)
    {
        if (scale == 100)
        {
            drawScene(scene, canvas, bounds, seconds);
            return;
        }

        const IntRect area = bounds.roundedOut();
        const float share = static_cast<float>(scale) / 100.0f;
        const IntSize size = Graphics::roundedRenderSize(area.dimensions().toFloat() * share);
        if (!scaled)
            scaled = std::make_unique<Graphics::Canvas>(std::make_unique<Graphics::Cpu::CpuBackend>(size));
        else if (scaled->size() != size)
            scaled->resize(size);
        if (const auto* bitmap = drawFrame(scene, *scaled, size, seconds))
        {
            canvas.stagingDraw(bounds, [&](const Graphics::PixelView view, const Graphics::Matrix3x2&) {
                const IntRect clip = IntRect::intersection(area, view.clippedPixels());
                if (clip.empty())
                    return;
                std::vector<int> columns(clip.width());
                for (int x = 0; x < clip.width(); ++x)
                    columns[x] = (clip.left + x - area.left) * size.x / area.width();
                for (int y = clip.top; y < clip.bottom; ++y)
                {
                    const Color* source = bitmap->pixel(0, (y - area.top) * size.y / area.height());
                    auto* row = view.scanLineAbs({ clip.left, y });
                    for (const int column : columns)
                        *row++ = source[column];
                }
            });
        }
    }

    class ScenePanel : public Controls::Panel
    {
    public:
        ScenePanel(const CreateParams& params, Settings& settings, HWND previewParent,
            UpdateCheck* updates = nullptr)
            : Panel{ params }, m_settings{ settings }, m_previewParent{ previewParent },
              m_updates{ updates }
        {
        }

        ~ScenePanel() override
        {
            m_frameTimer.close();
            if (m_window)
            {
                if (m_previewParent)
                    KillTimer(m_window, k_previewSizeTimer);
                RemoveWindowSubclass(m_window, windowSubclassProc, 1);
            }
        }

        void setScreen(const Screen* screen)
        {
            m_settings.setPlaybackDisplay(screen);
            m_frameInterval = TimerTicks{ static_cast<LONGLONG>(
                std::ceil(10'000'000.0 / appContext().playbackFrameRate())) };
            m_screenSize = screen ? screen->bounds.dimensions() : IntSize{};
            invalidate();
        }

        void start()
        {
            m_window = windowHandle();
            if (!SetWindowSubclass(m_window, windowSubclassProc, 1,
                reinterpret_cast<DWORD_PTR>(this)))
                throw std::runtime_error("Could not start screen saver playback.");
            if (m_previewParent && !SetTimer(windowHandle(), k_previewSizeTimer, 250, nullptr))
                throw std::system_error(lastWindowsError(),
                    "Could not start the preview size timer");
            m_nextFrameTime = Clock::now();
            using FallbackPolicy = ClaFiApps::WindowsFrameTimer::FallbackPolicy;
            const auto policy = FallbackPolicy::OnUnsupportedResolution;
            if (const auto error = m_frameTimer.open(form(), policy))
                throw std::system_error(error, "Could not create the frame timer");
            if (const auto error = scheduleFrame())
                throw std::system_error(error, "Could not start the frame timer");
            requestFramePaint();
            if (m_updates)
            {
                refreshUpdateNotice();
                m_updateConnection = m_updates->onChange(this, &ScenePanel::refreshUpdateNotice);
            }
        }

    private:
        static constexpr UINT_PTR k_previewSizeTimer = 1;
        using TimerTicks = std::chrono::duration<LONGLONG, std::ratio<1, 10'000'000>>;

        [[nodiscard]] std::error_code scheduleFrame()
        {
            const auto now = Clock::now();
            m_nextFrameTime += m_frameInterval;
            if (m_nextFrameTime <= now)
                m_nextFrameTime = now + m_frameInterval;
            return m_frameTimer.arm(m_nextFrameTime - now);
        }

        static LRESULT CALLBACK windowSubclassProc(HWND window, UINT message, WPARAM wParam,
            LPARAM lParam, UINT_PTR, DWORD_PTR data)
        {
            auto& scenePanel = *reinterpret_cast<ScenePanel*>(data);
            if (message == WM_DESTROY)
            {
                // A preview host in another process can destroy this window while
                // GetMessage is waiting. Wake the form loop so it sees the closed handle.
                scenePanel.m_frameTimer.close();
                RemoveWindowSubclass(window, windowSubclassProc, 1);
                scenePanel.m_window = nullptr;
                PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
            }
            if (message == WM_TIMER && wParam == k_previewSizeTimer && scenePanel.m_previewParent)
            {
                scenePanel.resizeToPreviewParent();
                return 0;
            }
            if (message == WM_PAINT && scenePanel.m_frameTimer.consumeFrameSignal())
            {
                scenePanel.requestFramePaint();
                const LRESULT result = DefSubclassProc(window, message, wParam, lParam);
                if (scenePanel.m_window && scenePanel.scheduleFrame())
                    PostMessageW(window, WM_CLOSE, 0, 0);
                return result;
            }
            return DefSubclassProc(window, message, wParam, lParam);
        }

        HWND windowHandle() const
        {
            return static_cast<PlatformImplementation::Windows::FormWindow&>(form().window()).handle();
        }

        void resizeToPreviewParent()
        {
            RECT bounds{};
            if (GetParent(windowHandle()) != m_previewParent || !GetClientRect(m_previewParent, &bounds))
            {
                PostMessageW(windowHandle(), WM_CLOSE, 0, 0);
                return;
            }
            const IntSize size{ bounds.right, bounds.bottom };
            if (size != m_previewSize
                && SetWindowPos(windowHandle(), nullptr, 0, 0, size.x, size.y, SWP_NOZORDER | SWP_NOACTIVATE))
                m_previewSize = size;
        }

        void requestFramePaint()
        {
            if (m_previewParent)
                resizeToPreviewParent();
            if (m_screenSize.x)
                invalidate();
        }

        void paintSurface(PaintEvent& event) override
        {
            auto& canvas = event.canvas();
            auto bounds = event.controlBounds();
            if (bounds.empty())
                return;
            if (!m_screenSize.x || m_previewParent)
            {
                canvas.fillRectangle(bounds, Color{0, 0, 0});
                if (!m_screenSize.x)
                    return;
                bounds = bounds.fitRect(static_cast<float>(m_screenSize.x), static_cast<float>(m_screenSize.y));
            }
            const double seconds = m_time.seconds();
            const bool gpu = canvas.backend()->type() != Graphics::BackendType::Cpu;
            if (gpu && !canvas.backend()->getNativeRenderTarget())
            {
                appContext().backendChoice()->set(BackendChoice::Cpu);
                return;
            }
            const int scale = gpu || m_previewParent ? 100 : appContext().renderScalePercent();
            std::optional<Graphics::ScopedCanvasClip> clip;
            if (m_previewParent)
                clip.emplace(canvas, bounds);
            drawPlaybackFrame(*m_settings.scene, canvas, bounds, seconds, scale, m_scaled);
        }

        void refreshUpdateNotice()
        {
            if (!m_updates->newerVersion().empty())
                m_updateNotice = Text{ StyledText{ TextStyles::Body,
                    ColoredText{ Color{255, 255, 255},
                        m_settings.scene->name(), L" ", m_updates->newerVersion(),
                        L" is available.\nLink in Settings \u2192 Information." } } };
            else if (m_updates->state() == UpdateState::Latest)
                m_updateNotice = {};
            invalidate();
        }

        void paintOverlay(PaintEvent& event) override
        {
            if (!m_screenSize.x || m_updateNotice.empty())
                return;
            FloatRect area = event.controlBounds().inflated(-event.scale(12));
            const float padding = event.scale(4);
            if (area.shortSide() <= 2 * padding)
                return;
            const auto size = textEngine().measureText(event.formContext(), m_updateNotice,
                MaxSize{ area.dimensions() - FloatPoint{ 2 * padding } });
            area.left = area.right - size.x - 2 * padding;
            area.top = area.bottom - size.y - 2 * padding;
            event.canvas().fillRectangle(area, Color{0, 0, 0, 140});
            area.inflate(-padding);
            textEngine().drawText(event.controlContext(), area, m_updateNotice,
                {VerticalTextAnchor::Top, HorizontalTextAnchor::Left});
        }

        Settings& m_settings;
        HWND m_previewParent;
        UpdateCheck* m_updates;
        Text m_updateNotice;
        ScopedEventConnection m_updateConnection;
        IntSize m_previewSize{};
        IntSize m_screenSize{};
        std::unique_ptr<Graphics::Canvas> m_scaled;
        const PlaybackTime m_time{ m_settings.scene->playbackSeconds() };
        ClaFiApps::WindowsFrameTimer m_frameTimer;
        HWND m_window{};
        TimerTicks m_frameInterval{};
        Clock::time_point m_nextFrameTime{};
    };

    struct PlaybackInput
    {
        HWND sceneWindow;
        POINT initialCursorPos;
        RECT screenBounds{};
        bool detectingGraphics{};
    };

    LRESULT CALLBACK playbackInputSubclassProc(HWND window, UINT message, WPARAM wParam,
        LPARAM lParam, UINT_PTR, DWORD_PTR data)
    {
        const auto& input = *reinterpret_cast<const PlaybackInput*>(data);
        if (message == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_SCREENSAVE && !input.detectingGraphics)
            return 0;
        // A mouse move cancels normal saver playback. A benchmark output can receive a
        // mouse move as soon as it appears under the pointer.
        if (input.detectingGraphics
            && (message == WM_MOUSEMOVE || message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL))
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
            if (point.x == input.initialCursorPos.x && point.y == input.initialCursorPos.y)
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
            return playbackInputSubclassProc(window, message, wParam, lParam, id,
                reinterpret_cast<DWORD_PTR>(&output.input));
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
            throw std::system_error(lastWindowsError(), "Could not create a screen saver window");
        if (!SetWindowSubclass(output->window, OutputWindow::windowProc, 1, reinterpret_cast<DWORD_PTR>(output.get())))
            throw std::runtime_error("Could not enable screen saver input.");
        if (mirror)
        {
            HRESULT hr = DwmRegisterThumbnail(output->window, input.sceneWindow, &output->mirror);
            if (SUCCEEDED(hr))
            {
                const FloatRect area = FloatRect::FromSize(r.dimensions().toFloat());
                const FloatSize size = mirror->bounds.dimensions().toFloat();
                const IntRect fit = area.fitRect(size.x, size.y).roundedOut();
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
        if (!input.detectingGraphics)
            ShowWindow(output->window, SW_SHOWNOACTIVATE);
        outputs.push_back(std::move(output));
    }

    void addWindowsForOtherDisplays(std::vector<std::unique_ptr<OutputWindow>>& outputs,
        PlaybackInput& input, const Screens& screens, const Screen& host, const Settings& settings)
    {
        const Screen* mirror = settings.selectedScreen.empty() ? &host : nullptr;
        for (const Screen& other : screens)
        {
            if (&other != &host)
                addOutput(outputs, input, other, mirror);
        }
    }

    void enterPlaybackFullscreen(FormBase& form, const IntRect& bounds)
    {
        const HMONITOR monitor = MonitorFromRect(reinterpret_cast<const RECT*>(&bounds),
            MONITOR_DEFAULTTONULL);
        auto& window = static_cast<PlatformImplementation::Windows::Window&>(form.window());
        if (const std::error_code error = window.enterFullscreenOn(monitor))
        {
            throw std::system_error(error, "Could not enter fullscreen on the playback display");
        }
    }

    int runPlayback(AppContext& context, Settings& settings, HWND parent, Control* owner = nullptr,
        UpdateCheck* updates = nullptr)
    {
        PlaybackInput input{};
        Form<ScenePanel> form{ context, parent ? WindowRole::Menu : WindowRole::Dialog,
            owner, settings, parent, updates };
        auto& formWindow = static_cast<PlatformImplementation::Windows::FormWindow&>(form.window());
        const HWND window = formWindow.handle();
        input.sceneWindow = window;
        GetCursorPos(&input.initialCursorPos);
        if (parent)
        {
            SetWindowLongPtrW(window, GWL_STYLE, WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS);
            SetLastError(ERROR_SUCCESS);
            if (!SetParent(window, parent))
            {
                if (const std::error_code error = lastWindowsError())
                {
                    throw std::system_error(error, "Could not attach the screen saver preview");
                }
            }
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
                    throw std::system_error(lastWindowsError(),
                        "Could not position the screen saver");
                std::vector<std::unique_ptr<OutputWindow>> next;
                addWindowsForOtherDisplays(next, input, connected, host, settings);
                outputs.swap(next);
            }
            else
                outputs.clear();
        };
        const auto refresh = [&] {
            Screens connected = connectedDisplays();
            const Screen* sceneScreen = playbackScreen(connected, settings.selectedScreen);
            form.setScreen(sceneScreen);
            if (screens != connected && form.isFullscreen())
                placeOutputs(connected, sceneScreen);
            screens = std::move(connected);
        };
        const ScopedEventConnection displayChange = formWindow.onDisplayChange(
            [&](PlatformImplementation::Windows::DisplayChangeEvent& event) {
                if (event.configurationChanged)
                    refresh();
            });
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
                enterPlaybackFullscreen(form, bounds);
            }
            else
            {
                form.setFullscreen(true);
                if (!form.isFullscreen())
                {
                    throw std::runtime_error("Could not switch the screen saver to full screen.");
                }
            }
            if (!SetWindowSubclass(window, playbackInputSubclassProc, 1,
                reinterpret_cast<DWORD_PTR>(&input)))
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
        PlaybackInput input{ .detectingGraphics = true };
        std::vector<std::unique_ptr<OutputWindow>> outputs;
        std::unique_ptr<Graphics::Canvas> scaled;
        const auto place = [&](FormBase& test) {
            const Screens screens = connectedDisplays();
            const Screen* screen = playbackScreen(screens, settings.selectedScreen);
            if (!screen)
                throw std::runtime_error("The selected playback display is disconnected.");
            const HWND window = static_cast<PlatformImplementation::Windows::FormWindow&>(test.window()).handle();
            input.sceneWindow = window;
            GetCursorPos(&input.initialCursorPos);
            enterPlaybackFullscreen(test, screen->bounds);
            addWindowsForOtherDisplays(outputs, input, screens, *screen, settings);
        };
        ClaFiApps::detectGraphicsSettings(owner, *settings.scene, [&](PathArt::Scene& scene, Graphics::Canvas& canvas, const FloatRect& bounds,
            int scale, double seconds) {
            drawPlaybackFrame(scene, canvas, bounds, seconds, scale, scaled);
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
            .site = L"https://clafi.dev/screensavers/",
            .updates = source,
            .defaultTheme = { L"Default", ClaFiApps::starterTheme() }, .offersRenderScale = true,
            .defaults = { .backend = BackendChoice::Cpu, .renderScalePercent = 50, .frameLimit = 0 },
            .checkForUpdatesAtStartup = false
        };
        Win32Application app{ { instance }, properties, Settings::schema(saver) };
        // Only the settings dialog commits preferences. Playback writes its own position file.
        app.context().setConfigFolderExists(false);
        Settings settings{ app, saver.create() };
        if (launch->mode == Mode::Preview)
            return runPlayback(app.context(), settings, launch->parent);

        if (launch->mode == Mode::Settings)
            return runSettings(app, settings, launch->parent);
        const int result = runPlayback(app.context(), settings, nullptr, nullptr, &app.context().updateCheck());
        settings.savePlaybackTime();
        return result;
    }
    catch (const std::exception& error)
    {
        if (launch->mode == Mode::Settings)
            MessageBoxA(launch->parent, error.what(), "Screen Saver Settings", MB_OK | MB_ICONERROR);
        return 1;
    }
}
