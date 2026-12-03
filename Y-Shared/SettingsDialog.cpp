#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "Frame.h"

import ClaFi.Platform.Windows;
import ClaFi.Platform.Windows.FormWindow;
import ClaFi.App.WindowApplication;
import ClaFi.App.Information;
import ClaFi.Controls.SceneOptions;
import ClaFiApps.StarterTheme;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.Label;
import ClaFi.Controls.Button;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Props;
import ClaFi.App.ApplicationProperties;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;

namespace ClaFiScreensavers
{
    using namespace ClaFi;
    using namespace ClaFi::Controls;
    using Clock = std::chrono::steady_clock;

    class ScenePreview : public Panel
    {
    public:
        ScenePreview(const CreateParams&, Settings&);
    protected:
        void paintSurface(PaintEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void nestedDrag(DragEvent&) override;
        void nestedPressUp(PressUpEvent&) override;
        void nestedMouseWheel(MouseWheelEvent&) override;
        void nestedDoubleClick(NestedDoubleClickEvent&) override;
    private:
        Settings& m_settings;
        Graphics::Canvas m_canvas{ std::make_unique<Graphics::Cpu::CpuBackend>(IntSize{1, 1}) };
        FloatRect m_area{};
        std::optional<PointInForm> m_drag;
        std::size_t m_view{};
        bool m_moved{};
        FloatRect localBounds() const { return { 0, 0, m_area.width(), m_area.height() }; }
        FloatPoint m_velocity{};
        Clock::time_point m_lastMove{};
        Clock::time_point m_start{ Clock::now() };
    public:
        PathArt::SceneTime time() const { return m_settings.timeAt(std::chrono::duration<double>(Clock::now() - m_start).count()); }
    private:
        EventRepeater m_tick;
    };

    ScenePreview::ScenePreview(const CreateParams& params, Settings& settings)
        : Panel{ params, ClickTarget::Self }, m_settings{ settings },
          m_tick{ [this](RepeatEvent&) { if (visible()) invalidate(); }, MilliSeconds{ 80 } }
    {
        setFixedHeight(144);
        m_tick.start();
    }

    void ScenePreview::paintSurface(PaintEvent& event)
    {
        m_area = event.controlBounds();
        const IntSize size{ static_cast<int>(m_area.width()), static_cast<int>(m_area.height()) };
        if (size.x <= 0 || size.y <= 0)
            return;
        if (size.x != m_canvas.width() || size.y != m_canvas.height())
            m_canvas.resize(size);
        const std::chrono::duration<double> elapsed = Clock::now() - m_start;
        if (const auto* bitmap = drawFrame(m_settings, m_canvas, nullptr, size, elapsed.count()))
            event.canvas().drawBitmap(*bitmap, m_area.topLeft());
    }

    void ScenePreview::nestedPressDown(PressDownEvent& event)
    {
        Panel::nestedPressDown(event);
        const auto point = event.clickPos();
        const FloatPoint local{ point.x - m_area.left, point.y - m_area.top };
        const FloatRect bounds = localBounds();
        if (event.control == this && m_settings.scene->dragMovesViewFrom(local, bounds))
        {
            m_view = m_settings.scene->viewIndexAt(local, bounds);
            m_drag = point;
            m_lastMove = Clock::now();
            m_velocity = {};
            m_moved = false;
            m_settings.scene->holdViewIn(m_view, true);
        }
    }

    void ScenePreview::nestedDrag(DragEvent& event)
    {
        if (!m_drag)
            return Panel::nestedDrag(event);
        const auto point = event.currentPos();
        const auto now = Clock::now();
        const float seconds = std::max(std::chrono::duration<float>(now - m_lastMove).count(), 1.0f / 120.0f);
        const FloatPoint movement{ point.x - m_drag->x, point.y - m_drag->y };
        if (movement.x != 0 || movement.y != 0)
        {
            m_velocity = movement * (1.0f / seconds);
            m_lastMove = now;
            m_settings.scene->dragViewIn(m_view, movement, localBounds());
        }
        m_drag = point;
        m_moved |= event.pastThreshold();
        event.lockHoveredControl();
        event.stopPropagation();
        invalidate();
    }

    void ScenePreview::nestedPressUp(PressUpEvent& event)
    {
        Panel::nestedPressUp(event);
        if (m_drag)
        {
            if (m_moved)
            {
                const bool still = Clock::now() - m_lastMove > std::chrono::milliseconds{ 80 };
                m_settings.scene->letGoView(still ? FloatPoint{} : m_velocity, localBounds());
            }
            else
                m_settings.scene->clickView(localBounds());
            m_drag.reset();
        }
    }

    void ScenePreview::nestedMouseWheel(MouseWheelEvent& event)
    {
        if (!m_settings.scene->offersView())
            return Panel::nestedMouseWheel(event);
        const FloatPoint local{ event.posOnForm.x - m_area.left, event.posOnForm.y - m_area.top };
        const auto index = m_settings.scene->viewIndexAt(local, localBounds());
        m_settings.scene->scrollViewIn(index, event.delta);
        event.handled = true;
        invalidate();
    }

    void ScenePreview::nestedDoubleClick(NestedDoubleClickEvent& event)
    {
        if (&event.clickedControl == this && m_settings.scene->doubleClickView(localBounds()))
            event.stopPropagation();
        else
            Panel::nestedDoubleClick(event);
    }

    class SettingsForm : public Panel
    {
    public:
        SettingsForm(const CreateParams&, Settings&);
        bool accepted{};
    protected:
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        void accept();
        Settings& m_settings;
        SceneOptions* m_options{};
    };

    SettingsForm::SettingsForm(const CreateParams& params, Settings& settings)
        : Panel{ params, UiElement::Dialog, PreferredSize{ 510, 496 }, MinSize{ 408, 275 } },
          m_settings{ settings }
    {
        const Text title{ settings.scene->name(), L" settings" };
        form().setWindowTitle(title.plainText());
        createTopBar<DialogTitle>(title, TitleButtons::Close);
        TabbedBox& tabs = createBody<TabbedBox>(TabsOrientation::HorizontalTop);
        Tab* firstTab{};
        const auto addPage = [&tabs, &firstTab](const wchar_t* name) -> StackPanel& {
            auto& scroll = tabs.pageControl().add<ScrollBoxWith<StackPanel>>(
                HostProps{ ScrollBars::Auto }, BodyProps{ Orientation::Vertical,
                    VerticalAlign::Top, Padding{ 14 }, Spacing{ 8 } });
            Tab& tab = tabs.strip().addTab(Text{ name }, Padding{ 14, 6 }, Page{ scroll });
            if (!firstTab)
                firstTab = &tab;
            return scroll.body();
        };
        StackPanel& scenePage = addPage(L"Scene");
        ScenePreview& preview = scenePage.add<ScenePreview>(settings);
        if (!settings.scene->gestures().empty())
        {
            Text hint;
            for (const auto& gesture : settings.scene->gestures())
                hint << gesture.name << L" " << gesture.effect << L". ";
            scenePage.add<Label>(hint, WordWrap::Yes);
        }
        m_options = &scenePage.add<SceneOptions>(*settings.scene, SceneOptionBindings{
            .theme = settings.theme, .weather = settings.weather,
            .setTheme = [&settings](std::size_t index, SceneOptionEdit edit) {
                if (edit == SceneOptionEdit::Pick)
                    settings.theme = index;
                settings.scene->setTheme(index);
            },
            .setWeather = [&settings](const PathArt::SceneWeather& weather, SceneOptionEdit edit) {
                if (edit == SceneOptionEdit::Pick)
                    settings.weather = weather;
                settings.scene->setWeather(weather);
            },
            .setLook = [&settings](std::size_t index, SceneOptionEdit) {
                settings.scene->setLook(static_cast<PathArt::SceneLook>(index));
            },
            .choose = [&settings](std::size_t choice, std::size_t option) { settings.scene->chooseOption(choice, option); },
            .toggle = [&settings](std::size_t index) { settings.scene->setSwitch(index, !settings.scene->isSwitchOn(index)); },
            .viewChanged = [&preview] { preview.invalidate(); },
            .time = [&preview] { return preview.time(); }
        });
        StackPanel& performance = addPage(L"Performance");
        performance.add<GraphicsSettings>(settings.graphics);
        tabs.strip().onCurrentItemChange([this, firstTab](CurrentItemChangeEvent& event) {
            if (event.previousItem == firstTab)
                m_options->restorePreview();
        });

        StackPanel& info = addPage(L"Information");
        info.add<Label>(Text{ BoldText{ settings.scene->name() } });
        wchar_t description[192]{};
        if (LoadStringW(GetModuleHandleW(nullptr), 2, description, 192))
            info.add<Label>(Text{ description }, WordWrap::Yes);
        info.add<Label>(Text{ L"ClaFi Screensavers" });
        info.add<LabelWithTextLayout>(builtWithClaFi());
        info.add<Label>(Text{ L"One animation cycle takes ",
            std::to_wstring(settings.scene->cycleDuration().count()), L" seconds." });
        if (settings.scene->name() == L"Earth")
            info.add<Label>(Text{ L"Map data from Natural Earth." });
        if (settings.scene->name() == L"Soft Hours")
            info.add<Label>(Text{ L"Inspired by Salvador Dal\u00ed's The Persistence of Memory (1931)." });

        StackPanel& footer = createBottomBar<StackPanel>(Orientation::Horizontal,
            Padding{ 12, 8 }, Spacing{ 8 });
        footer.add<FlexSpacer>();
        auto& ok = footer.add<Button>(L"OK", HorizontalTextAnchor::Center);
        ok.setFixedWidth(76);
        ok.onClick([this](ClickEvent&) { accept(); });
        auto& cancel = footer.add<Button>(L"Cancel", HorizontalTextAnchor::Center);
        cancel.setFixedWidth(76);
        cancel.onClick([this](ClickEvent&) { form().close(); });
        firstTab->select();
    }

    void SettingsForm::accept()
    {
        m_options->restorePreview();
        const LSTATUS status = m_settings.save();
        if (status != ERROR_SUCCESS)
        {
            wchar_t detail[512]{};
            FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                status, 0, detail, 512, nullptr);
            const std::wstring error = std::format(L"Could not save the screen saver settings.\n{} ({})", detail, status);
            MessageBoxW(static_cast<PlatformImplementation::Windows::FormWindow&>(form().window()).handle(),
                error.c_str(), L"Screen Saver Settings", MB_OK | MB_ICONERROR);
            return;
        }
        accepted = true;
        form().close();
    }

    void SettingsForm::nestedKeyDown(KeyDownEvent& event)
    {
        if (!event.handled && (event.key == Keys::Escape || event.key == Keys::Return))
        {
            event.handled = true;
            if (event.key == Keys::Escape)
                form().close();
            else
                accept();
            return;
        }
        Panel::nestedKeyDown(event);
    }

    int runSettings(HWND owner)
    {
        wchar_t sceneName[64]{};
        LoadStringW(GetModuleHandleW(nullptr), 3, sceneName, 64);
        const ApplicationProperties properties{
            .name = Text{ sceneName, L" settings" }, .publisher = L"ClaFi",
            .defaultTheme = { L"Default", ClaFiApps::starterTheme() }
        };
        WindowApplication<Win32Platform> app{ { GetModuleHandleW(nullptr) }, properties, {} };
        Settings settings;
        auto form = app.createDialog<SettingsForm>(settings);
        const HWND window = static_cast<PlatformImplementation::Windows::FormWindow&>(form->window()).handle();
        SetWindowLongPtrW(window, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner));
        form->execute();
        return form->accepted ? IDOK : IDCANCEL;
    }
}
