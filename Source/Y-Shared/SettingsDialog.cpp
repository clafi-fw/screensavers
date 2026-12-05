#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "Frame.h"
#include "Screens.h"

import ClaFi.Core.System.Utils;
import ClaFi.Platform.Windows.FormWindow;
import ClaFi.App.WindowApplication;
import ClaFi.App.Information;
import ClaFi.Controls.SceneOptions;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.Label;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.Divider;
import ClaFi.Controls.Base.SplitButtonBase;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.TextEngine;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.InkWell;
import ClaFi.App.ApplicationProperties;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.UpdateCheck;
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

    void previewPlayback(Control& owner, Settings&);

    class PreviewHint : public LabelWithTextLayout
    {
    public:
        PreviewHint(const CreateParams& params, Text hint)
            : LabelWithTextLayout{ params, std::move(hint), TextFormat{ TextAlign::Center, InkGrade::Muted },
                HorizontalTextAnchor::Center, WordWrap::Yes }
        {
            setBalancedWrapStart(0);
        }
    };

    class ScenePreview : public Panel
    {
    public:
        ScenePreview(const CreateParams&, Settings&);
        void showFullscreen(Control& owner);
        void setScreen(const Screen*);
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
        bool m_connected{};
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
        setFixedSize(FixedSize{256, 144});
        m_tick.start();
    }

    void ScenePreview::setScreen(const Screen* screen)
    {
        m_connected = screen != nullptr;
        if (screen)
        {
            const auto size = FloatRect{0, 0, 360, 144}.fitRect(
                static_cast<float>(screen->bounds.width()), static_cast<float>(screen->bounds.height())).dimensions();
            setFixedSize(FixedSize{size.x, size.y});
        }
        invalidate();
    }

    void ScenePreview::paintSurface(PaintEvent& event)
    {
        if (!m_tick.active())
            return;
        m_area = event.controlBounds();
        if (!m_connected)
        {
            event.canvas().fillRectangle(m_area, Color{0, 0, 0});
            return;
        }
        const IntSize size{ static_cast<int>(m_area.width()), static_cast<int>(m_area.height()) };
        if (size.x <= 0 || size.y <= 0)
            return;
        if (size.x != m_canvas.width() || size.y != m_canvas.height())
            m_canvas.resize(size);
        const std::chrono::duration<double> elapsed = Clock::now() - m_start;
        if (const auto* bitmap = drawFrame(m_settings, m_canvas, size, elapsed.count()))
            event.canvas().drawBitmap(*bitmap, m_area.topLeft());
    }

    void ScenePreview::showFullscreen(Control& owner)
    {
        m_tick.stop();
        try
        {
            previewPlayback(owner, m_settings);
        }
        catch (const std::exception& error)
        {
            MessageBoxA(static_cast<PlatformImplementation::Windows::FormWindow&>(form().window()).handle(),
                error.what(), "Screen Saver Preview", MB_OK | MB_ICONERROR);
        }
        m_tick.start();
    }

    void ScenePreview::nestedPressDown(PressDownEvent& event)
    {
        Panel::nestedPressDown(event);
        const auto point = event.clickPos();
        const FloatPoint local{ point.x - m_area.left, point.y - m_area.top };
        const FloatRect bounds = localBounds();
        if (m_connected && event.control == this && m_settings.scene->dragMovesViewFrom(local, bounds))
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
        if (!m_connected || !m_settings.scene->offersView())
            return Panel::nestedMouseWheel(event);
        const FloatPoint local{ event.posOnForm.x - m_area.left, event.posOnForm.y - m_area.top };
        const auto index = m_settings.scene->viewIndexAt(local, localBounds());
        m_settings.scene->scrollViewIn(index, event.delta);
        event.handled = true;
        invalidate();
    }

    void ScenePreview::nestedDoubleClick(NestedDoubleClickEvent& event)
    {
        if (m_connected && &event.clickedControl == this && m_settings.scene->doubleClickView(localBounds()))
            event.stopPropagation();
        else
            Panel::nestedDoubleClick(event);
    }

    class ScreenMap : public Panel
    {
    public:
        ScreenMap(const CreateParams& params, const Screens& screens, Settings& settings,
            std::function<void(const std::wstring&)> select)
            : Panel{params, ClickTarget::Self}, m_screens{screens}, m_settings{settings}
        {
            setFixedHeight(144);
            onClick([this, select = std::move(select)](ClickEvent& event) {
                const auto point = event.clickPos();
                for (std::size_t i = 0; i < m_tiles.size() && i < m_screens.size(); ++i)
                    if (m_tiles[i].contains(point.x, point.y))
                    {
                        select(m_screens[i].id);
                        return;
                    }
            });
        }

        void topologyChanged()
        {
            m_tiles.clear();
            invalidate();
        }

    protected:
        void paintSurface(PaintEvent& event) override
        {
            m_tiles.clear();
            if (m_screens.empty())
                return;
            auto desktop = m_screens.front().bounds;
            for (const auto& screen : m_screens)
            {
                desktop.left = std::min(desktop.left, screen.bounds.left);
                desktop.top = std::min(desktop.top, screen.bounds.top);
                desktop.right = std::max(desktop.right, screen.bounds.right);
                desktop.bottom = std::max(desktop.bottom, screen.bounds.bottom);
            }
            auto area = event.controlBounds();
            area.inflate(-event.scale(4));
            if (area.empty())
                return;
            const auto layout = area.fitRect(static_cast<float>(desktop.width()), static_cast<float>(desktop.height()));
            const float scale = layout.width() / desktop.width();
            auto& colors = event.controlContext();
            for (const auto& screen : m_screens)
            {
                const auto& r = screen.bounds;
                FloatRect tile{layout.left + (r.left - desktop.left) * scale, layout.top + (r.top - desktop.top) * scale,
                    layout.left + (r.right - desktop.left) * scale, layout.top + (r.bottom - desktop.top) * scale};
                m_tiles.push_back(tile);
                tile.inflate(-std::min(event.scale(2), std::min(tile.width(), tile.height()) * 0.1f));
                const bool lit = m_settings.selectedScreen.empty() || screen.id == m_settings.selectedScreen;
                event.canvas().fillRectangle(tile, lit ? colors.selectionRgb() : colors.surfaceRgb());
                event.canvas().drawRectangle(tile, lit ? colors.indicatorRgb() : colors.textRgb(InkGrade::Strong),
                    event.scale(lit ? 2 : 1));
                textEngine().drawText(colors, tile, Text{screen.number},
                    {VerticalTextAnchor::Center, HorizontalTextAnchor::Center});
            }
        }
    private:
        const Screens& m_screens;
        Settings& m_settings;
        std::vector<FloatRect> m_tiles;
    };

    class ScreenChoice : public SplitButtonBase
    {
    public:
        ScreenChoice(const CreateParams& params, Text caption, Text dimensions)
            : SplitButtonBase{ params, UiElement::ListItem, IndicatorStyle::Radio, IndicatorVisibility::Always,
                MouseFocus::Self, ClickTarget::Self, NavigationReach::Yes, WordWrap::Yes, std::move(caption) }
        {
            if (!dimensions.empty())
                createSecondaryPart<Label>(std::move(dimensions), WordWrap::No, Padding{ 0.0f });
        }
    };

    class ScreenSettings : public StackPanel
    {
    public:
        ScreenSettings(const CreateParams& params, Settings& settings, ScenePreview& preview)
            : StackPanel{params, Orientation::Vertical, Spacing{4}}, m_settings{settings}, m_preview{preview},
              m_map{add<ScreenMap>(m_screens, settings, [this](const std::wstring& id) { select(id); })},
              m_choices{addDisplayChoices()}
        {
            refresh();
        }
        void refresh()
        {
            auto screens = connectedScreens();
            readMonitorModels(screens);
            if (screens == m_screens && !m_choices.controls().empty())
                return;
            m_screens = std::move(screens);
            m_map.topologyChanged();
            m_choices.clearControls();
            addChoice(L"Mirror", {});
            for (const auto& screen : m_screens)
            {
                auto label = screen.number;
                if (!screen.model.empty())
                    label += L" \u2014 " + screen.model;
                addChoice(std::format(L"Show on display {}{}", label, screen.primary ? L" \u2014 primary" : L""),
                    screen.id, std::format(L"({} \u00d7 {})", screen.bounds.width(), screen.bounds.height()));
            }
            if (!m_settings.selectedScreen.empty() && !playbackScreen(m_screens, m_settings.selectedScreen))
                addChoice(L"Show on disconnected display", m_settings.selectedScreen);
            updateSelection();
        }
    private:
        StackPanel& addDisplayChoices()
        {
            add<Divider>();
            return add<StackPanel>(Orientation::Vertical, Spacing{ 4 });
        }

        void addChoice(std::wstring text, std::wstring id, std::wstring dimensions = {})
        {
            auto& button = m_choices.add<ScreenChoice>(Text{std::move(text)}, Text{std::move(dimensions)});
            button.onGetState([this, id](GetStateEvent& e) { e.state.selected = m_settings.selectedScreen == id; });
            button.onClick([this, id](ClickEvent&) { select(id); });
        }
        void select(const std::wstring& id)
        {
            m_settings.selectedScreen = id;
            updateSelection();
        }
        void updateSelection()
        {
            m_preview.setScreen(playbackScreen(m_screens, m_settings.selectedScreen));
            m_choices.invalidateChildrenStates();
            m_map.invalidate();
        }
        Settings& m_settings;
        ScenePreview& m_preview;
        Screens m_screens;
        ScreenMap& m_map;
        StackPanel& m_choices;
    };

    class PlaybackGraphicsSettings : public GraphicsSettings
    {
    public:
        PlaybackGraphicsSettings(const CreateParams& params, Settings& settings)
            : GraphicsSettings{ params, GraphicsPreferences{ params.form.appContext().backendChoice(),
                  params.form.appContext().renderScale() } },
              m_limits{ addFrameLimitRow() }
        {
            m_limits.add<Label>(L"Frame limit:", TextFormat{ InkGrade::Strong }, MinSize{ 88, 0 },
                MaxSize{ 88, k_maxFloat }, VerticalTextAnchor::Center);
            for (const int fps : k_frameLimits)
            {
                const auto caption = fps ? std::to_wstring(fps) : L"Unlimited";
                auto& button = m_limits.add<ToolButton>(Text{ caption }, MouseFocus::Self, ButtonViewMode::TextLabel,
                    ShowSelectionOnSurface::Yes, HorizontalTextAnchor::Center, VerticalAlign::Center,
                    TooltipText{ fps ? std::format(L"Limit playback to {} frames per second.", fps)
                        : L"Draw the next frame as soon as the renderer is ready." });
                button.setFixedWidth(fps ? 54 : 76);
                button.onGetState([&settings, fps](GetStateEvent& event) { event.state.selected = settings.frameLimit() == fps; });
                const auto pick = [this, fps, &button](ClickEventBase& event) {
                    event.stopPropagation();
                    button.makeCurrentItem();
                    appContext().frameLimit()->set(fps);
                    m_limits.invalidateChildrenStates();
                };
                button.onClick([pick](ClickEvent& event) { pick(event); });
                button.onContextPopup([pick](ContextPopupEvent& event) {
                    if (event.mousePos)
                        pick(event);
                });
                if (fps == settings.frameLimit())
                    m_limits.setCurrentItem(button);
            }
        }

    protected:
        void nestedKeyDown(KeyDownEvent& event) override
        {
            GraphicsSettings::nestedKeyDown(event);
            if (event.handled || !event.modifiers.empty())
                return;
            Control* target{};
            if (event.key == Keys::Down && !m_limits.isFocused())
                target = m_limits.currentItem();
            if (event.key == Keys::Up && m_limits.isFocused())
            {
                for (const auto& control : controls())
                {
                    if (auto* row = dynamic_cast<StackViewBase*>(control.get());
                        row && row != &m_limits && row->visible() && row->enabled(true))
                    {
                        target = row->currentItem();
                    }
                }
            }
            if (target && target->trySetFocus())
            {
                target->scrollIntoView();
                event.handled = true;
            }
        }

    private:
        SingleSelectionStackView& addFrameLimitRow()
        {
            add<Divider>();
            return add<SingleSelectionStackView>(Orientation::Horizontal, Spacing{ 3 });
        }

        SingleSelectionStackView& m_limits;
    };

    static Text settingsFolderText(AppContext& context)
    {
        const auto directory = std::filesystem::absolute(context.config().path()).parent_path();
        const auto folderLink = [&context](const std::filesystem::path& target, Ink ink) {
            auto pieces = context.fileLink(target).pieces();
            for (auto& piece : pieces)
                piece.style.ink = ink;
            return Text{ std::move(pieces) };
        };
        const Text folder = folderLink(directory, InkWell::spotInk());
        const std::wstring root = Platform::appDataPath();
        const auto& path = folder.plainText();
        const std::size_t prefix = path.starts_with(root) ? root.size() : 0;

        Text text{ L"Settings folder:\n", VSpace{ 8.0f }, L"\n", TextIndent{ 12.0f } };
        text << folder.selectedText({ prefix, path.size() - prefix });
        if (prefix)
        {
            text << ColoredText{ InkGrade::Muted, L"\nin " };
            text << folderLink(root, InkWell::textInk(InkGrade::Muted));
        }
        return text;
    }

    class SettingsForm : public Panel
    {
    public:
        SettingsForm(const CreateParams&, Settings&);
    protected:
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        void accept();
        Settings& m_settings;
        SceneOptions* m_options{};
        std::optional<ScreenWatcher> m_screenWatcher;
        ScopedEventConnection m_updateConnection;
    };

    SettingsForm::SettingsForm(const CreateParams& params, Settings& settings)
        : Panel{ params, UiElement::Dialog, PreferredSize{ 510, settings.scene->offersThemes() ? 620.0f : 496.0f },
              MinSize{ 408, 275 } },
          m_settings{ settings }
    {
        const Text title{ settings.scene->name(), L" settings" };
        form().setWindowTitle(title.plainText());
        createTopBar<DialogTitle>(title, TitleButtons::Close);
        TabbedBox& tabs = createBody<TabbedBox>(TabsOrientation::HorizontalTop);
        tabs.pageControl().setRadius(0.0f);
        tabs.pageControl().setBorder(Thickness::None);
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
        scenePage.setSpacing(Spacing{ 3.0f });
        auto& previewRow = scenePage.add<StackPanel>(Orientation::Horizontal, HorizontalAlign::Center);
        ScenePreview& preview = previewRow.add<ScenePreview>(settings);
        if (!settings.scene->gestures().empty())
        {
            Text hint;
            for (const auto& gesture : settings.scene->gestures())
                hint << gesture.name << L" " << gesture.effect << L". ";
            scenePage.add<PreviewHint>(std::move(hint));
        }
        scenePage.add<Divider>();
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
        addPage(L"Graphics").add<PlaybackGraphicsSettings>(settings);
        auto& screens = addPage(L"Screens").add<ScreenSettings>(settings, preview);
        m_screenWatcher.emplace(static_cast<PlatformImplementation::Windows::FormWindow&>(form().window()).handle(),
            [&screens] { screens.refresh(); });
        tabs.strip().onCurrentItemChange([this, firstTab](CurrentItemChangeEvent& event) {
            if (event.previousItem == firstTab)
                m_options->restorePreview();
        });

        StackPanel& info = addPage(L"Information");
        info.setVerticalAlign(VerticalAlign::Fill);
        info.setSpacing(Spacing{ 10.0f });
        info.add<TextBox>(ReadOnly::Yes, Padding{ 0.0f },
            Text{ StyledText{ TextStyles::Title, settings.scene->name() }, Space{ 8.0f },
                ColoredText{ InkGrade::Muted, L"Version ", appContext().version() } });

        auto& updates = appContext().updateCheck();
        constexpr MinSize updateControlMinSize{ 136.0f, 0.0f };
        auto& updateSection = info.add<StackPanel>(UiElement::Section, Orientation::Vertical,
            VerticalAlign::Top, Padding{ 8.0f }, Spacing{ 10.0f });
        auto& statusRow = updateSection.add<StackPanel>(Orientation::Horizontal, Spacing{ 8.0f });
        auto& status = statusRow.add<TextBox>(ReadOnly::Yes, Padding{ 0.0f }, VerticalAlign::Center);
        statusRow.add<FlexSpacer>();
        auto& check = statusRow.add<Button>(updateControlMinSize, VerticalAlign::Center, HorizontalTextAnchor::Center);
        check.onGetState([&updates](GetStateEvent& e) { e.state.enabled = updates.state() != UpdateState::Checking; });
        check.onClick([&updates](ClickEvent&) { updates.start(); });

        auto& optionsRow = updateSection.add<StackPanel>(Orientation::Horizontal, Spacing{ 8.0f });
        auto& lastCheck = optionsRow.add<TextBox>(ReadOnly::Yes, Padding{ 0.0f }, VerticalAlign::Center);
        optionsRow.add<FlexSpacer>();
        auto& automatic = optionsRow.add<CheckBox>(L"Check automatically",
            TooltipText{ L"Check for updates when full-screen playback starts, at most once every 24 hours." },
            updateControlMinSize, VerticalAlign::Center);
        automatic.onGetState([&updates](GetStateEvent& e) { e.state.selected = updates.automatic(); });
        automatic.onClick([&updates, &automatic](ClickEvent&) {
            updates.setAutomatic(!updates.automatic());
            automatic.invalidateState();
        });
        const auto refresh = [&updates, &status, &lastCheck, &check] {
            const auto shown = updates.newerVersion().empty() ? updates.state() : UpdateState::Newer;
            Text answer;
            switch (shown)
            {
                case UpdateState::Unchecked: answer << L"No update check yet"; break;
                case UpdateState::Checking: answer << L"Checking for updates\u2026"; break;
                case UpdateState::Latest: answer << L"You're up to date"; break;
                case UpdateState::Newer:
                    answer << LinkText{ updates.releaseAddress(), L"Version ", updates.newerVersion(), L" is available" };
                    break;
                case UpdateState::Failed: answer << L"Could not check for updates"; break;
            }
            status.text() = Text{ StyledText{ TextStyles::SubHeading, answer } };
            const auto time = updates.answeredAt();
            const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
            lastCheck.text() = Text{ StyledText{ TextStyles::SubBody, L"Last checked: ",
                time ? ageSpelling(*time, now) : L"Never" } };
            check.text() = Text{ TextAlign::Center, updates.state() == UpdateState::Failed ? L"Try again" : L"Check for updates" };
            check.invalidateState();
        };
        m_updateConnection = ScopedEventConnection{ updates.onChange([this, refresh](UpdateCheckEvent&) {
            refresh();
            invalidateFormAlign();
        }) };
        refresh();

        Text about;
        for (const UINT id : { 2u, 4u, 5u }) // Description, repeat information and optional scene note.
        {
            wchar_t line[192]{};
            if (LoadStringW(GetModuleHandleW(nullptr), id, line, 192))
                about << line << L"\n\n";
        }
        about << ColoredText{ InkGrade::Muted, appContext().publisher() } << L"\n\n" << builtWithClaFi();
        if (settings.scene->name() == L"Earth")
            about << L"\n\nMap data from " << LinkText{ L"https://naturalearthdata.com", L"Natural Earth" } << L".";
        if (settings.scene->name() == L"Soft Hours")
            about << L"\n\nInspired by Salvador Dal\u00ed's "
                  << LinkText{ L"https://www.moma.org/collection/works/79018", L"The Persistence of Memory" }
                  << L" (1931).";
        info.add<TextBox>(ReadOnly::Yes, Padding{ 0.0f }, HorizontalAlign::Left,
            MaxSize{ 400.0f, k_maxFloat }, std::move(about));

        info.add<FlexSpacer>();
        info.add<LabelWithTextLayout>(settingsFolderText(appContext()), WordWrap::Yes);

        StackPanel& footer = createBottomBar<StackPanel>(Orientation::Horizontal,
            UiElement::ToolBar, Radius{ 0.0f }, Padding{ 12, 8 }, Spacing{ 8 });
        auto& play = footer.add<Button>(L"Preview", HorizontalTextAnchor::Center);
        play.setFixedWidth(76);
        play.onClick([this, &play, &preview](ClickEvent&) {
            m_options->restorePreview();
            preview.showFullscreen(play);
        });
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
        try
        {
            m_settings.save();
        }
        catch (const std::system_error& error)
        {
            const std::wstring message = L"Could not save the screen saver settings.\n" + errorDescription(error.code());
            MessageBoxW(static_cast<PlatformImplementation::Windows::FormWindow&>(form().window()).handle(),
                message.c_str(), L"Screen Saver Settings", MB_OK | MB_ICONERROR);
            return;
        }
        form().close();
    }

    void SettingsForm::nestedKeyDown(KeyDownEvent& event)
    {
        if (!event.handled && (event.key == Keys::Escape || (event.key == Keys::Return && !bottomBar()->isFocused())))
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

    int runSettings(WindowApplicationBase& app, Settings& settings, HWND owner)
    {
        auto form = app.createDialog<SettingsForm>(settings);
        if (!owner || owner == GetDesktopWindow())
            return form->execute();

        // Screen Saver Settings passes its property page. The enclosing window owns
        // the title bar and the OK and Cancel buttons.
        owner = GetAncestor(owner, GA_ROOT);
        if (!owner || owner == GetDesktopWindow())
            return 1;
        const HWND window = static_cast<PlatformImplementation::Windows::FormWindow&>(form->window()).handle();
        SetWindowLongPtrW(window, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner));
        if (GetWindow(window, GW_OWNER) != owner)
            return 1;
        struct RestoreOwner
        {
            HWND window;
            ~RestoreOwner()
            {
                if (window && IsWindow(window))
                {
                    EnableWindow(window, TRUE);
                    SetForegroundWindow(window);
                }
            }
        } restore{ IsWindowEnabled(owner) ? owner : nullptr };
        if (restore.window)
            EnableWindow(owner, FALSE);

        // Windows clears GW_OWNER when the window in the other process goes away.
        EventRepeater watchOwner{ [window, owner, &restore](RepeatEvent& tick) {
            if (GetWindow(window, GW_OWNER) != owner)
            {
                restore.window = nullptr;
                tick.stop = true;
                PostMessageW(window, WM_CLOSE, 0, 0);
            }
        }, MilliSeconds{ 200 } };
        watchOwner.start();
        return form->execute();
    }
}
