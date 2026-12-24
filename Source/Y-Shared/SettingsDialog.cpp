#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "Frame.h"
#include "Screens.h"

import ClaFi.Core.System.Utils;
import ClaFi.Platform.Windows.FormWindow;
import ClaFi.App.WindowApplication;
import ClaFi.App.Information;
import ClaFi.App.Settings;
import ClaFiApps.SceneViewPanel;
import ClaFiApps.PlaybackClock;
import ClaFi.PathArt.Controls.SceneOptions;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.MessageDialog;
import ClaFi.Controls.Label;
import ClaFi.Controls.Button;
import ClaFi.Controls.Divider;
import ClaFi.Controls.Base.SplitButtonBase;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.TextEngine;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Props;
import ClaFi.App.ApplicationProperties;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.UpdateCheck;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

namespace ClaFiScreensavers
{
    using namespace ClaFi;
    using namespace ClaFi::Controls;
    using namespace ClaFi::PathArt::Controls;

    void previewPlayback(Control& owner, Settings&);
    void detectPlaybackGraphics(Control& owner, Settings&);

    static void showSettingsError(Control& owner, const std::wstring_view title, const Text& message)
    {
        MessageDialog dialog{ owner, title, message, MessageIcon::Error };
        dialog.setPlacement(FormPlacement::Center, owner.form().geometry());
        dialog.executeOk();
    }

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

    class ScenePreview : public ClaFiApps::SceneViewPanel
    {
    public:
        ScenePreview(const CreateParams&, Settings&);
        void showFullscreen(Control& owner);
        void setScreen(const Screen*);
        void pauseAnimation();
    protected:
        void paintSurface(PaintEvent&) override;
    private:
        Settings& m_settings;
        Graphics::Canvas m_canvas{ std::make_unique<Graphics::Cpu::CpuBackend>(IntSize{1, 1}) };
        bool m_screenConnected{};
        PlaybackTime m_playbackTime{ m_settings.scene->playbackSeconds() };
    public:
        PathArt::SceneTime sceneTime() const
        {
            return m_settings.scene->timeAt(m_playbackTime.seconds());
        }
    private:
        ClaFiApps::PlaybackClock m_playbackClock;
        bool m_showingFullscreen{};
    };

    ScenePreview::ScenePreview(const CreateParams& params, Settings& settings)
        : SceneViewPanel{ params, ClickTarget::Self }, m_settings{ settings },
          m_playbackClock{ params.form, [this] {
              if (form().isMinimized() || form().rectOfControl(this, true).empty())
                  m_playbackClock.stop();
              else
                  invalidate();
          }, ClaFiApps::PlaybackDisplay::SelectedByHost }
    {
        setFixedSize(FixedSize{256, 144});
    }

    void ScenePreview::setScreen(const Screen* screen)
    {
        m_screenConnected = screen != nullptr;
        if (screen)
        {
            const FloatSize size = FloatRect::FromSize({ 360, 144 }).fitRect(
                static_cast<float>(screen->bounds.width()), static_cast<float>(screen->bounds.height())).dimensions();
            setFixedSize(FixedSize{ size });
        }
        else
            pauseAnimation();
        invalidate();
    }

    void ScenePreview::paintSurface(PaintEvent& event)
    {
        if (m_showingFullscreen)
            return;
        const FloatRect area = event.controlBounds();
        if (!m_screenConnected)
        {
            event.canvas().fillRectangle(area, Color{0, 0, 0});
            return;
        }
        const IntSize size = area.dimensions().toInt();
        if (!hasArea(size))
            return;
        if (size != m_canvas.size())
            m_canvas.resize(size);
        if (!m_playbackClock.active())
        {
            if (m_settings.scene->offersPlaybackResume())
                m_playbackTime = PlaybackTime{ m_settings.scene->playbackSeconds() };
            m_playbackClock.start();
        }
        showScene(*m_settings.scene, area, FloatRect::FromSize(size.toFloat()));
        advanceView();
        if (const auto* bitmap = drawFrame(*m_settings.scene, m_canvas, size, m_playbackTime.seconds()))
            event.canvas().drawBitmap(*bitmap, area.topLeft());
    }

    void ScenePreview::showFullscreen(Control& owner)
    {
        {
            const ScopedPushPop<bool> fullscreen{ m_showingFullscreen, true };
            pauseAnimation();
            try
            {
                previewPlayback(owner, m_settings);
            }
            catch (const std::exception& error)
            {
                showSettingsError(owner, L"Screen Saver Preview", Text{ fromUtf8(error.what()) });
            }
        }
        invalidate();
    }

    void ScenePreview::pauseAnimation()
    {
        m_playbackClock.stop();
        clearScene();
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
                    if (m_tiles[i].contains(point))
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
            IntRect desktop{};
            for (const Screen& screen : m_screens)
                desktop.unionWith(screen.bounds);
            if (desktop.empty())
                return;
            const FloatRect area = event.controlBounds().inflated(-event.scale(4));
            if (area.empty())
                return;
            const auto layout = area.fitRect(static_cast<float>(desktop.width()), static_cast<float>(desktop.height()));
            const float scale = layout.width() / desktop.width();
            auto& colors = event.controlContext();
            for (const auto& screen : m_screens)
            {
                const IntRect& bounds = screen.bounds;
                FloatRect tile = FloatRect::FromCorners(
                    layout.topLeft() + (bounds.topLeft() - desktop.topLeft()).toFloat() * scale,
                    layout.topLeft() + (bounds.bottomRight() - desktop.topLeft()).toFloat() * scale);
                m_tiles.push_back(tile);
                tile.inflate(-std::min(event.scale(2), tile.shortSide() * 0.1f));
                const bool lit = m_settings.selectedScreen.empty() || screen.id == m_settings.selectedScreen;
                event.canvas().fillRectangle(tile, lit ? colors.selectionRgb() : colors.surfaceRgb());
                event.canvas().drawRectangle(tile, lit ? colors.indicatorRgb() : colors.textRgb(InkGrade::Strong),
                    event.scale(lit ? 2 : 1));
                textEngine().drawText(colors, tile, Text{ std::to_wstring(m_tiles.size()) },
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
            : SplitButtonBase{ params, Elements::ListItem, IndicatorStyle::Radio, IndicatorVisibility::Always,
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
              m_map{add<ScreenMap>(m_screens, settings, [this](const std::wstring& id) {
                  selectDisplay(id);
              })},
              m_choices{createDisplayChoicePanel()}
        {
            refreshDisplayChoices();
        }
        void refreshDisplayChoices()
        {
            Screens screens = connectedDisplays();
            if (screens == m_screens && m_choices.hasControls())
                return;
            m_screens = std::move(screens);
            m_map.topologyChanged();
            m_choices.clearControls();
            addDisplayChoice(L"Mirror", {});
            for (std::size_t index = 0; index < m_screens.size(); ++index)
            {
                const Screen& screen = m_screens[index];
                std::wstring label = std::to_wstring(index + 1);
                if (!screen.model.empty())
                    label += L" \u2014 " + screen.model;
                addDisplayChoice(std::format(L"Show on display {}{}", label,
                    screen.primary ? L" \u2014 primary" : L""),
                    screen.id, std::format(L"({} \u00d7 {})", screen.bounds.width(), screen.bounds.height()));
            }
            if (!m_settings.selectedScreen.empty() && !playbackScreen(m_screens, m_settings.selectedScreen))
                addDisplayChoice(L"Show on disconnected display", m_settings.selectedScreen);
            updateSelection();
        }
    private:
        StackPanel& createDisplayChoicePanel()
        {
            add<Divider>();
            return add<StackPanel>(Orientation::Vertical, Spacing{ 4 });
        }

        void addDisplayChoice(std::wstring text, std::wstring id, std::wstring dimensions = {})
        {
            auto& button = m_choices.add<ScreenChoice>(Text{std::move(text)}, Text{std::move(dimensions)});
            button.bindChoice([this, id]() {
                return m_settings.selectedScreen == id;
            }, [this, id]() {
                selectDisplay(id);
            });
        }
        void selectDisplay(const std::wstring& id)
        {
            m_settings.selectedScreen = id;
            updateSelection();
        }
        void updateSelection()
        {
            const Screen* screen = playbackScreen(m_screens, m_settings.selectedScreen);
            m_settings.setPlaybackDisplay(screen);
            m_preview.setScreen(screen);
            m_choices.invalidateChildrenStates();
            m_map.invalidate();
        }
        Settings& m_settings;
        ScenePreview& m_preview;
        Screens m_screens;
        ScreenMap& m_map;
        StackPanel& m_choices;
    };

    class SettingsForm : public Panel
    {
    public:
        SettingsForm(const CreateParams&, Settings&);
    protected:
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        struct Preferences
        {
            std::size_t theme{};
            PathArt::SceneWeather weather{};
            BackendChoice backend{};
            int renderScale{};
            double frameLimit{};
            bool resumesPlayback{};
            bool checksAutomatically{};

            bool operator==(const Preferences&) const = default;
        };
    private:
        [[nodiscard]] Preferences preferences();
        void readSceneView();
        void rememberSettings();
        void updateApply();
        bool apply();
        void accept();
    private:
        Settings& m_settings;
        SceneOptions* m_options{};
        Button* m_applyButton{};
        Preferences m_savedPreferences{};
        std::wstring m_savedScreen{};
        PathArt::SceneLook m_selectedLook{ m_settings.scene->look() };
        Dom::Section m_currentView{ appContext().config().childSection(L"View") };
        Dom::Section m_savedView{};
        bool m_hasUnsavedChanges{};
        ScopedEventConnection m_formPainted;
        ScopedEventConnection m_displayChange;
        ScopedEventConnection m_graphicsDetectionConnection;
        bool m_detectingGraphics{};
    };

    static float settingsHeight(const PathArt::Scene& scene)
    {
        if (!scene.offersThemes())
        {
            return 496.0f;
        }
        const bool compact = std::ranges::any_of(scene.choices(), &PathArt::SceneChoice::selectsTheme);
        return compact ? 536.0f : 620.0f;
    }

    SettingsForm::SettingsForm(const CreateParams& params, Settings& settings)
        : Panel{ params, Elements::Dialog, PreferredSize{ 510, settingsHeight(*settings.scene) },
              MinSize{ 408, 275 } },
          m_settings{ settings }
    {
        const Text title{ settings.scene->name(), L" settings" };
        form().setWindowTitle(title.plainText());
        createTopBar<DialogTitle>(title, TitleButtons::Close);
        TabbedBox& tabs = createBody<TabbedBox>(TabPlacement::Top);
        tabs.pageControl().setRadius(0.0f);
        tabs.pageControl().setBorder(Thickness::None);
        Tab* firstTab{};
        const auto addTab = [&tabs, &firstTab](const wchar_t* name) -> ScrollBox& {
            auto [scroll, tab] = tabs.addPage<ScrollBox>(
                BodyProps{ ScrollBars::Auto }, Text{ name }, Padding{ 14, 6 });
            if (!firstTab)
                firstTab = &tab;
            return scroll;
        };
        constexpr Padding pagePadding{ 14 };
        const auto addPage = [&](const wchar_t* name) -> StackPanel& {
            return addTab(name).createBody<StackPanel>(Orientation::Vertical, VerticalAlign::Top, pagePadding, Spacing{ 8 });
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
        const PathArt::Scene& scene = *settings.scene;
        const bool resumeOnly = scene.offersPlaybackResume() && !scene.offersThemes()
            && !scene.offersLooks() && scene.choices().empty() && scene.switches().empty();
        if (!resumeOnly)
        {
            scenePage.add<Divider>();
        }
        m_options = &scenePage.add<SceneOptions>(*settings.scene, SceneOptionBindings{
            .selectedThemeIndex = settings.theme, .weather = settings.weather,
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
            .setLook = [this, &settings](std::size_t index, SceneOptionEdit edit) {
                settings.scene->setLook(static_cast<PathArt::SceneLook>(index));
                if (edit == SceneOptionEdit::Pick)
                {
                    m_selectedLook = settings.scene->look();
                }
            },
            .chooseOption = [&settings](const std::size_t choiceIndex,
                const std::size_t optionIndex) {
                settings.scene->chooseOption(choiceIndex, optionIndex);
            },
            .toggleSwitch = [&settings](const std::size_t switchIndex) {
                settings.scene->setSwitch(switchIndex, !settings.scene->isSwitchOn(switchIndex));
            },
            .viewChanged = [&preview] { preview.invalidate(); },
            .time = [&preview] { return preview.sceneTime(); }
        });
        m_graphicsDetectionConnection = appContext().events().connect(
            [this](DetectGraphicsSettingsEvent& request) {
                if (m_detectingGraphics)
                    return;
                const ScopedPushPop<bool> detectingGraphics{ m_detectingGraphics, true };
                detectPlaybackGraphics(request.sender(), m_settings);
            });
        addPage(L"Graphics").add<GraphicsSettings>();
        auto& screens = addPage(L"Screens").add<ScreenSettings>(settings, preview);
        auto& window = static_cast<PlatformImplementation::Windows::FormWindow&>(form().window());
        m_displayChange = window.onDisplayChange(
            [&screens](PlatformImplementation::Windows::DisplayChangeEvent& event) {
                if (event.configurationChanged)
                    screens.refreshDisplayChoices();
            });
        tabs.tabStrip().onCurrentItemChange([this, firstTab, &preview](CurrentItemChangeEvent& event) {
            if (event.previousItem == firstTab)
            {
                preview.pauseAnimation();
                m_options->restoreSelectedOptions();
            }
        });

        auto& info = addTab(L"Information").createBody<InformationPage>(InformationPageOptions{
            .showThemeCompatibility = false,
            .savesSettingsOnAccept = true,
            .automaticUpdateTooltip = L"Check for updates when full-screen playback starts, at most once every 24 hours."
        });
        info.setPadding(pagePadding);
        info.setVerticalAlign(VerticalAlign::Fill);

        info.add<FlexSpacer>();
        info.add<LabelWithTextLayout>(settingsFolderText(appContext()), WordWrap::Yes);

        StackPanel& footer = createBottomBar<StackPanel>(Orientation::Horizontal,
            Elements::ToolBar, Radius{ 0.0f }, k_dialogBarPadding, Spacing{ 8 });
        const auto addButton = [&footer](std::wstring_view caption) -> Button& {
            Button& button = footer.add<Button>(caption, HorizontalTextAnchor::Center);
            button.setFixedWidth(76);
            return button;
        };
        Button& play = addButton(L"Preview");
        play.onClick([this, &play, &preview](ClickEvent&) {
            m_options->restoreSelectedOptions();
            preview.showFullscreen(play);
        });
        footer.add<FlexSpacer>();
        addButton(L"OK").onClick(this, &SettingsForm::accept);
        addButton(L"Cancel").onClick(&params.form, &FormBase::close);
        m_applyButton = &addButton(L"Apply");
        m_applyButton->bindEnabled([this] {
            return m_hasUnsavedChanges;
        });
        m_applyButton->onClick(this, &SettingsForm::apply);
        firstTab->select();
        rememberSettings();
        m_formPainted = appContext().events().connect([this](FormPaintedEvent& event) {
            if (&event.sender() == &form())
            {
                updateApply();
            }
        });
    }

    SettingsForm::Preferences SettingsForm::preferences()
    {
        AppContext& context = appContext();
        return {
            .theme = m_settings.theme,
            .weather = m_settings.weather,
            .backend = context.backendChoice() ? context.backendChoice()->get() : BackendChoice::Cpu,
            .renderScale = context.renderScale()->get(),
            .frameLimit = context.frameLimit()->get(),
            .resumesPlayback = m_settings.scene->resumePlayback(),
            .checksAutomatically = context.updateCheck().automaticChecksEnabled()
        };
    }

    void SettingsForm::readSceneView()
    {
        const PathArt::Scene& scene = *m_settings.scene;
        if (scene.look() != m_selectedLook || !m_currentView.child(scene.name()))
        {
            return;
        }
        Dom::Section& view = m_currentView.childSection(scene.name());
        if (!scene.offersView())
        {
            scene.storeView(view);
            return;
        }
        scene.storePlayback(view);
        if (scene.offersPlaybackResume())
        {
            // The preview advances the playback clock without editing a preference.
            (view / L"PlaybackSeconds").set(0.0);
        }
        if (view.child(L"Camera"))
        {
            Dom::Section& camera = view.childSection(L"Camera");
            if (camera.valueOr<bool>(L"FollowWalker"))
            {
                // High Wire pans automatically while the camera follows the walker.
                (camera / L"ZoomPanX").set(0.0f);
                (camera / L"ZoomPanY").set(0.0f);
            }
        }
    }

    void SettingsForm::rememberSettings()
    {
        m_savedPreferences = preferences();
        m_savedScreen = m_settings.selectedScreen;
        readSceneView();
        m_savedView = m_currentView;
        m_hasUnsavedChanges = false;
        m_applyButton->invalidateState();
    }

    void SettingsForm::updateApply()
    {
        bool hasChanges = preferences() != m_savedPreferences || m_settings.selectedScreen != m_savedScreen;
        if (!hasChanges)
        {
            readSceneView();
            hasChanges = !Dom::sameValue(m_currentView, m_savedView);
        }
        if (m_hasUnsavedChanges != hasChanges)
        {
            m_hasUnsavedChanges = hasChanges;
            m_applyButton->invalidateState();
        }
    }

    bool SettingsForm::apply()
    {
        m_options->restoreSelectedOptions();
        try
        {
            m_settings.save();
            rememberSettings();
            return true;
        }
        catch (const std::system_error& error)
        {
            showSettingsError(*this, L"Screen Saver Settings",
                Text{ L"Could not save the screen saver settings.\n", errorDescription(error.code()) });
            return false;
        }
    }

    void SettingsForm::accept()
    {
        if (apply())
        {
            form().close();
        }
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
