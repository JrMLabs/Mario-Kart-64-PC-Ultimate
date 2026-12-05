#include "PortMenu.h"
#include "MenuLanguage.h"
#include "UIWidgets.h"
#include <initializer_list>
#include "racing/bonus_customization.h"
#include "port/Game.h"
#include "port/CrashMonitor.h"
#include "ship/window/gui/GuiMenuBar.h"
#include "ship/window/gui/GuiElement.h"
#include <variant>
#include "ship/utils/StringHelper.h"
#include <spdlog/fmt/fmt.h>
#include <variant>
#include <tuple>
#include "ResolutionEditor.h"
#include "port/LocalMultiplayer.h"
#include "port/MultiplayerDisplays.h"

#include "engine/tracks/Track.h"
#include "engine/TrackBrowser.h"
#include "engine/mods/ModManager.h"
#include "engine/tracks/KalimariDesert.h"
#include "engine/tracks/ToadsTurnpike.h"

#ifdef __SWITCH__
#include <ship/port/switch/SwitchImpl.h>
#endif

extern "C" {
extern s32 gGamestateNext;
extern s32 gMenuSelection;
#include "audio/external.h"
#include "defines.h"
#include "effects.h"
#include "racing/actors.h"
#include "update_objects.h"
#include "save.h"
}

namespace GameUI {
extern std::shared_ptr<PortMenu> mPortMenu;

using namespace UIWidgets;

void PortMenu::AddSidebarEntry(std::string sectionName, std::string sidebarName, uint32_t columnCount) {
    assert(!sectionName.empty());
    assert(!sidebarName.empty());
    menuEntries.at(sectionName).sidebars.emplace(sidebarName, SidebarEntry{ .columnCount = columnCount });
    menuEntries.at(sectionName).sidebarOrder.push_back(sidebarName);
}

WidgetInfo& PortMenu::AddWidget(WidgetPath& pathInfo, std::string widgetName, WidgetType widgetType) {
    assert(!widgetName.empty());                        // Must be unique
    assert(menuEntries.contains(pathInfo.sectionName)); // Section/header must already exist
    assert(menuEntries.at(pathInfo.sectionName).sidebars.contains(pathInfo.sidebarName)); // Sidebar must already exist
    std::unordered_map<std::string, SidebarEntry>& sidebar = menuEntries.at(pathInfo.sectionName).sidebars;
    uint8_t column = pathInfo.column;
    if (sidebar.contains(pathInfo.sidebarName)) {
        while (sidebar.at(pathInfo.sidebarName).columnWidgets.size() < column + 1) {
            sidebar.at(pathInfo.sidebarName).columnWidgets.push_back({});
        }
    }
    SidebarEntry& entry = sidebar.at(pathInfo.sidebarName);
    entry.columnWidgets.at(column).push_back({ .name = widgetName, .type = widgetType });
    WidgetInfo& widget = entry.columnWidgets.at(column).back();
    switch (widgetType) {
        case WIDGET_CHECKBOX:
        case WIDGET_CVAR_CHECKBOX:
            widget.options = std::make_shared<CheckboxOptions>();
            break;
        case WIDGET_SLIDER_FLOAT:
        case WIDGET_CVAR_SLIDER_FLOAT:
            widget.options = std::make_shared<FloatSliderOptions>();
            break;
        case WIDGET_SLIDER_INT:
        case WIDGET_CVAR_SLIDER_INT:
            widget.options = std::make_shared<IntSliderOptions>();
            break;
        case WIDGET_COMBOBOX:
        case WIDGET_CVAR_COMBOBOX:
        case WIDGET_AUDIO_BACKEND:
        case WIDGET_VIDEO_BACKEND:
            widget.options = std::make_shared<ComboboxOptions>();
            break;
        case WIDGET_BUTTON:
            widget.options = std::make_shared<ButtonOptions>();
            break;
        case WIDGET_WINDOW_BUTTON:
            widget.options = std::make_shared<ButtonOptions>(ButtonOptions{ .size = Sizes::Inline });
            break;
        case WIDGET_COLOR_24:
        case WIDGET_COLOR_32:
            break;
        case WIDGET_SEARCH:
        case WIDGET_SEPARATOR:
        case WIDGET_SEPARATOR_TEXT:
        case WIDGET_TEXT:
        default:
            widget.options = std::make_shared<WidgetOptions>();
    }
    return widget;
}

void PortMenu::AddSettings() {
    // Add Settings menu
    AddMenuEntry("Settings", "gSettings.Menu.SettingsSidebarSection");
    // General Settings
    AddSidebarEntry("Settings", "General", 3);
    AddSidebarEntry("Settings", "Language", 1);
    WidgetPath languagePath = { "Settings", "Language", SECTION_COLUMN_1 };
    AddWidget(languagePath, "Select the menu language. Changes apply immediately.", WIDGET_TEXT);
    AddWidget(languagePath, "Language", WIDGET_CUSTOM)
        .CustomFunction([](WidgetInfo&) {
            const auto drawFlag = [](bool french, const char* label, int value) {
                const bool selected = CVarGetInteger("gSettings.Menu.Language", 0) == value;
                ImGui::PushID(value);
                if (selected) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
                const float h = ImGui::GetFrameHeight() * 1.6f;
                const float w = h * 1.2f;
                const std::string buttonLabel = std::string("       ") + label + "###language";
                if (ImGui::Button(buttonLabel.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, h))) {
                    CVarSetInteger("gSettings.Menu.Language", value);
                    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
                }
                if (selected) ImGui::PopStyleColor();
                const ImVec2 p = ImGui::GetItemRectMin();
                const float x=p.x+8, y=p.y+h*0.2f, fw=w*0.8f, fh=h*0.6f;
                auto* d=ImGui::GetWindowDrawList();
                const ImU32 white=IM_COL32(255,255,255,255), red=IM_COL32(200,20,45,255), blue=IM_COL32(20,45,120,255);
                d->AddRectFilled(ImVec2(x,y),ImVec2(x+fw,y+fh),blue);
                if(french) {
                    d->AddRectFilled(ImVec2(x+fw/3,y),ImVec2(x+fw*2/3,y+fh),white);
                    d->AddRectFilled(ImVec2(x+fw*2/3,y),ImVec2(x+fw,y+fh),red);
                } else {
                    d->PushClipRect(ImVec2(x,y),ImVec2(x+fw,y+fh),true);
                    d->AddLine(ImVec2(x,y),ImVec2(x+fw,y+fh),white,fh*0.25f);
                    d->AddLine(ImVec2(x,y+fh),ImVec2(x+fw,y),white,fh*0.25f);
                    d->AddLine(ImVec2(x,y),ImVec2(x+fw,y+fh),red,fh*0.09f);
                    d->AddLine(ImVec2(x,y+fh),ImVec2(x+fw,y),red,fh*0.09f);
                    d->AddRectFilled(ImVec2(x+fw*0.38f,y),ImVec2(x+fw*0.62f,y+fh),white);
                    d->AddRectFilled(ImVec2(x,y+fh*0.32f),ImVec2(x+fw,y+fh*0.68f),white);
                    d->AddRectFilled(ImVec2(x+fw*0.43f,y),ImVec2(x+fw*0.57f,y+fh),red);
                    d->AddRectFilled(ImVec2(x,y+fh*0.40f),ImVec2(x+fw,y+fh*0.60f),red);
                    d->PopClipRect();
                }
                d->AddRect(ImVec2(x,y),ImVec2(x+fw,y+fh),IM_COL32(100,100,100,255));
                ImGui::PopID();
            };
            drawFlag(true, "Français", 1);
            drawFlag(false, "English", 0);
        });
    WidgetPath path = { "Settings", "General", SECTION_COLUMN_1 };

    static bool isFullscreen = false;
#ifndef __SWITCH__
    AddWidget(path, "Toggle Fullscreen", WIDGET_CHECKBOX)
        .ValuePointer(&isFullscreen)
        .PreFunc([](WidgetInfo& info) { isFullscreen = Ship::Context::GetRawInstance()->GetWindow()->IsFullscreen(); })
        .Callback([](WidgetInfo& info) { Ship::Context::GetRawInstance()->GetWindow()->ToggleFullscreen(); })
        .Options(CheckboxOptions().Tooltip("Toggles Fullscreen On/Off."));
#endif

    AddWidget(path, "Startup Behaviour", WIDGET_CVAR_COMBOBOX)
        .CVar("gSkipIntro")
        .Options(ComboboxOptions()
            .ComboMap(introBehaviourOptions)
            .Tooltip("Select which scene or menu the game launch to."));

    AddWidget(path, "Menu Theme", WIDGET_CVAR_COMBOBOX)
        .CVar("gSettings.Menu.Theme")
        .Options(ComboboxOptions()
                     .Tooltip("Changes the Theme of the Menu Widgets.")
                     .ComboMap(menuThemeOptions)
                     .DefaultIndex(Colors::LightBlue));
    AddWidget(path, "Menu Extent", WIDGET_CVAR_COMBOBOX)
        .CVar("gSettings.Menu.Extent")
        .Options(ComboboxOptions()
                     .Tooltip("Changes the extent of the onscreen menu")
                     .ComboMap(menuExtentOptions)
                     .DefaultIndex(MenuExtent::Condensed));

    AddWidget(path, "Menu Scale: %.0fx", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar("gSettings.Menu.Scale")
        .PreFunc([](WidgetInfo& info) { info.isHidden = !CVarGetInteger("gSettings.Menu.Extent", 0); })
        .Options(FloatSliderOptions()
                     .Tooltip("Adjust the scale for the menu.")
                     .Min(1.0f)
                     .Max(2.0f)
                     .DefaultValue(1.0f)
                     .Format("%.1f")
                     .Step(0.1f));
    AddWidget(path, "Controller pak screen", WIDGET_CVAR_CHECKBOX)
        .CVar("gControllerPakScreen")
        .Options(CheckboxOptions().Tooltip(
            "Enables the Controller Pak screen when starting the game."));
#if not defined(__SWITCH__) and not defined(__WIIU__)
    AddWidget(path, "Menu Controller Navigation", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_IMGUI_CONTROLLER_NAV)
        .Options(CheckboxOptions().Tooltip(
            "Allows controller navigation of the Spaghetti menu (Settings, Enhancements,...)\nCAUTION: "
            "This will disable game inputs while the menu is visible.\n\nD-pad to move between "
            "items, A to select, B to move up in scope."));
    AddWidget(path, "Cursor Always Visible", WIDGET_CVAR_CHECKBOX)
        .CVar("gSettings.CursorVisibility")
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetForceCursorVisibility(
                CVarGetInteger("gSettings.CursorVisibility", 0));
        })
        .Options(CheckboxOptions().Tooltip("Makes the cursor always visible, even in full screen."));
#endif
    AddWidget(path, "Search In Sidebar", WIDGET_CVAR_CHECKBOX)
        .CVar("gSettings.Menu.SidebarSearch")
        .Callback([](WidgetInfo& info) {
            if (CVarGetInteger("gSettings.Menu.SidebarSearch", 0)) {
                mPortMenu->InsertSidebarSearch();
            } else {
                mPortMenu->RemoveSidebarSearch();
            }
        })
        .Options(CheckboxOptions().Tooltip(
            "Displays the Search menu as a sidebar entry in Settings instead of in the header."));
    AddWidget(path, "Search Input Autofocus", WIDGET_CVAR_CHECKBOX)
        .CVar("gSettings.Menu.SearchAutofocus")
        .Options(CheckboxOptions().Tooltip(
            "Search input box gets autofocus when visible. Does not affect using other widgets."));
    AddWidget(path, "Show FPS counter", WIDGET_CVAR_CHECKBOX)
        .CVar("gShowFpsCounter")
        .Options(CheckboxOptions().DefaultValue(false).Tooltip(
            "Shows the current rendered frames per second in the top-left corner."));
    AddWidget(path, "Enable Tab fast-forward", WIDGET_CVAR_CHECKBOX)
        .CVar("gTabFastForward")
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            "Hold Tab while the game has keyboard focus to run gameplay as fast as the hardware allows. "
            "Temporarily bypasses FPS pacing, VSync waits and interpolation frames; audio is muted to avoid backlog. "
            "Release Tab to restore normal speed. Takes priority over the alternate-assets Tab hotkey. Saved graphics settings are preserved."));
    AddWidget(path, "Alt Assets Tab hotkey", WIDGET_CVAR_CHECKBOX)
        .CVar("gEnhancements.Mods.AlternateAssetsHotkey")
        .Options(
            CheckboxOptions().Tooltip("Allows pressing the Tab key to toggle alternate assets").DefaultValue(true));
#ifndef __SWITCH__
    AddWidget(path, "Open App Files Folder", WIDGET_BUTTON)
        .Callback([](WidgetInfo& info) {
            std::string filesPath = Ship::Context::GetRawInstance()->GetAppDirectoryPath();
            SDL_OpenURL(std::string("file:///" + std::filesystem::absolute(filesPath).string()).c_str());
        })
        .Options(ButtonOptions().Tooltip("Opens the folder that contains the save and mods folders, etc."));
#endif

    // Audio Settings
    path.sidebarName = "Audio";
    AddSidebarEntry("Settings", "Audio", 3);
    AddWidget(path, "Master Volume: %.0f%%", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar("gGameMasterVolume")
        .Options(FloatSliderOptions()
                     .Tooltip("Adjust the overall sound volume.")
                     .ShowButtons(false)
                     .Format("")
                     .IsPercentage());
    AddWidget(path, "Main Music Volume: %.0f%%", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar("gMainMusicVolume")
        .Options(FloatSliderOptions()
                     .Tooltip("Adjust the background music volume.")
                     .ShowButtons(false)
                     .Format("")
                     .IsPercentage());
    AddWidget(path, "Sound Effects Volume: %.0f%%", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar("gSFXMusicVolume")
        .Options(FloatSliderOptions()
                     .Tooltip("Adjust the sound effects volume.")
                     .ShowButtons(false)
                     .Format("")
                     .IsPercentage());
    AddWidget(path, "Environment Volume: %.0f%%", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar("gEnvironmentVolume")
        .Options(FloatSliderOptions()
                     .Tooltip("Adjust the environment volume.")
                     .ShowButtons(false)
                     .Format("")
                     .IsPercentage());
    AddWidget(path, "Audio API", WIDGET_AUDIO_BACKEND);

    // Graphics Settings
    static int32_t maxFps;
    const char* tooltip = "";
    if (Ship::Context::GetRawInstance()->GetWindow()->GetWindowBackend() == Fast::WindowBackend::FAST3D_DXGI_DX11) {
        maxFps = MAX_FPS;
        tooltip = "Uses Matrix Interpolation to create extra frames, resulting in smoother graphics. This is "
                  "purely visual and does not impact game logic, execution of glitches etc.\n\nA higher target "
                  "FPS than your monitor's refresh rate will waste resources, and might give a worse result.";
    } else {
        maxFps = Ship::Context::GetRawInstance()->GetWindow()->GetCurrentRefreshRate();
        tooltip = "Uses Matrix Interpolation to create extra frames, resulting in smoother graphics. This is "
                  "purely visual and does not impact game logic, execution of glitches etc.";
    }
    path.sidebarName = "Graphics";
    AddSidebarEntry("Settings", "Graphics", 3);
    AddWidget(path, "Renderer API (Needs reload)", WIDGET_VIDEO_BACKEND);

    AddWidget(path, "Internal Resolution: %.0f%%", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_INTERNAL_RESOLUTION)
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetResolutionMultiplier(
                CVarGetFloat(CVAR_INTERNAL_RESOLUTION, 1));
        })
        .PreFunc([](WidgetInfo& info) {
            if (mPortMenu->disabledMap.at(DISABLE_FOR_ADVANCED_RESOLUTION_ON).active &&
                mPortMenu->disabledMap.at(DISABLE_FOR_VERTICAL_RES_TOGGLE_ON).active) {
                info.activeDisables.push_back(DISABLE_FOR_ADVANCED_RESOLUTION_ON);
                info.activeDisables.push_back(DISABLE_FOR_VERTICAL_RES_TOGGLE_ON);
            } else if (mPortMenu->disabledMap.at(DISABLE_FOR_LOW_RES_MODE_ON).active) {
                info.activeDisables.push_back(DISABLE_FOR_LOW_RES_MODE_ON);
            }
        })
        .Options(
            FloatSliderOptions()
                .Tooltip("Multiplies your output resolution by the value inputted, as a more intensive but effective "
                         "form of anti-aliasing.")
                .ShowButtons(false)
                .IsPercentage()
                .Format("")
                .Min(0.5f)
                .Max(4.0f));

#ifndef __WIIU__
    AddWidget(path, "Anti-aliasing (MSAA): %d", WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_MSAA_VALUE)
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetMsaaLevel(CVarGetInteger(CVAR_MSAA_VALUE, 1));
        })
        .Options(
            IntSliderOptions()
                .Tooltip("Activates MSAA (multi-sample anti-aliasing) from 2x up to 8x, to smooth the edges of "
                         "rendered geometry.\n"
                         "Higher sample count will result in smoother edges on models, but may reduce performance.")
                .Min(1)
                .Max(8)
                .DefaultValue(1));
#endif

    AddWidget(path, "Current FPS: %d", WIDGET_CVAR_SLIDER_INT)
        .CVar("gInterpolationFPS")
        .Callback([](WidgetInfo& info) {
            int32_t defaultValue = std::static_pointer_cast<IntSliderOptions>(info.options)->defaultValue;
            if (CVarGetInteger(info.cVar, defaultValue) == defaultValue) {
                info.name = "Current FPS: Original (%d)";
            } else {
                info.name = "Current FPS: %d";
            }
        })
        .PreFunc([](WidgetInfo& info) {
            if (mPortMenu->disabledMap.at(DISABLE_FOR_MATCH_REFRESH_RATE_ON).active)
                info.activeDisables.push_back(DISABLE_FOR_MATCH_REFRESH_RATE_ON);
        })
        .Options(IntSliderOptions().Tooltip(tooltip).Min(30).Max(maxFps).DefaultValue(30));
    AddWidget(path, "Match Refresh Rate", WIDGET_BUTTON)
        .Callback([](WidgetInfo& info) {
            int hz = Ship::Context::GetRawInstance()->GetWindow()->GetCurrentRefreshRate();
            if (hz >= 30 && hz <= MAX_FPS) {
                CVarSetInteger("gInterpolationFPS", hz);
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            }
        })
        .PreFunc([](WidgetInfo& info) { info.isHidden = mPortMenu->disabledMap.at(DISABLE_FOR_NOT_DIRECTX).active; })
        .Options(ButtonOptions().Tooltip("Matches interpolation value to the current game's window refresh rate."));
    AddWidget(path, "Match Refresh Rate", WIDGET_CVAR_CHECKBOX)
        .CVar("gMatchRefreshRate")
        .PreFunc([](WidgetInfo& info) { info.isHidden = mPortMenu->disabledMap.at(DISABLE_FOR_DIRECTX).active; })
        .Options(CheckboxOptions().Tooltip("Matches interpolation value to the current game's window refresh rate."));
    AddWidget(path, "Jitter fix : >= % d FPS", WIDGET_CVAR_SLIDER_INT)
        .CVar("gExtraLatencyThreshold")
        .PreFunc([](WidgetInfo& info) { info.isHidden = mPortMenu->disabledMap.at(DISABLE_FOR_NOT_DIRECTX).active; })
        .Options(IntSliderOptions()
                     .Tooltip("When Interpolation FPS setting is at least this threshold, add one frame of input "
                              "lag (e.g. 16.6 ms for 60 FPS) in order to avoid jitter. This setting allows the "
                              "CPU to work on one frame while GPU works on the previous frame.\nThis setting "
                              "should be used when your computer is too slow to do CPU + GPU work in time.")
                     .Min(0)
                     .Max(MAX_FPS)
                     .DefaultValue(80));
    AddWidget(path, "Enable Vsync", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_VSYNC_ENABLED)
        .PreFunc([](WidgetInfo& info) { info.isHidden = mPortMenu->disabledMap.at(DISABLE_FOR_NO_VSYNC).active; })
        .Options(CheckboxOptions().Tooltip("Enables Vsync."));
    AddWidget(path, "Windowed Fullscreen", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SDL_WINDOWED_FULLSCREEN)
        .PreFunc([](WidgetInfo& info) {
            info.isHidden = mPortMenu->disabledMap.at(DISABLE_FOR_NO_WINDOWED_FULLSCREEN).active;
        })
        .Options(CheckboxOptions().Tooltip("Enables Windowed Fullscreen Mode."));
    AddWidget(path, "Allow multiple ImGui windows", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENABLE_MULTI_VIEWPORTS)
        .PreFunc(
            [](WidgetInfo& info) { info.isHidden = mPortMenu->disabledMap.at(DISABLE_FOR_NO_MULTI_VIEWPORT).active; })
        .Options(CheckboxOptions()
                     .Tooltip("Allows multiple ImGui windows to be opened at once (Does not effect the game or the splitscreen modes). Requires a reload to take effect.")
                     .DefaultValue(true));
    AddWidget(path, "Texture Filter (Needs reload)", WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_TEXTURE_FILTER)
        .Options(ComboboxOptions().Tooltip("Sets the applied Texture Filtering.").ComboMap(textureFilteringMap));

    AddWidget(path, "MK64 Reloaded HD textures", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_MK64_RELOADED_HD)
        .Options(CheckboxOptions().DefaultValue(false).Tooltip(
            "Install the SpaghettiKart O2R pack in Mods. Turn off to use the original textures. Restart the game to apply."));

    path.sidebarName = "Controls";
    AddSidebarEntry("Settings", "Controls", 1);
    AddWidget(path,
              "This interface can be a little daunting. Please bear with us as we work to improve the experience "
              "and address some known issues.\n"
              "\n"
              "At first glance, you may notice several input devices displayed below the 'Clear All' button. "
              "Some of these might be other controllers connected to your computer, while others may be "
              "duplicated controllers (a known issue). We recommend clicking on the box with the " ICON_FA_EYE
              " icon and the name of any disconnected or unused controllers to hide their inputs. Make sure the "
              "target controller remains visible.\n"
              "\n"
              "If you encounter issues connecting your controller or registering inputs, try closing Steam or "
              "any other external input software. Alternatively, test a different controller to determine if "
              "it's a compatibility issue.\n",
              WIDGET_TEXT);
    AddWidget(path, "Bindings", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Popout Bindings Window", WIDGET_WINDOW_BUTTON)
        .CVar(CVAR_CONTROLLER_CONFIGURATION_WINDOW_OPEN)
        .WindowName("Input Editor")
        .Options(ButtonOptions().Tooltip("Enables the separate Bindings Window.").Size(Sizes::Inline));
}
int32_t motionBlurStrength;

void PortMenu::AddMultiplayer() {
    AddMenuEntry("Multiplayer", "gSettings.Menu.MultiplayerSidebarSection");
    AddSidebarEntry("Multiplayer", "Local play", 1);
    WidgetPath path = { "Multiplayer", "Local play", SECTION_COLUMN_1 };
    static const auto outsideRace = [](WidgetInfo& info) {
        info.options->disabled = !MultiplayerOptions_CanChange();
        info.options->disabledTooltip = "Return to the game menu to change multiplayer options.";
    };
    AddWidget(path, "Enable Amped Up cups", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_AMPED_UP_GP)
        .PreFunc([](WidgetInfo& info) {
            info.options->disabled = !MultiplayerOptions_CanChange() || !AmpedUp_IsAvailable();
            info.options->disabledTooltip = AmpedUp_IsAvailable() ? "Return to the game menu to change available cups."
                : "Import the full AmpedUpExtras folder in Mods, then restart the game.";
        })
        .Options(CheckboxOptions().DefaultValue(true)
            .Tooltip("Adds four Amped Up cups after Special Cup in Grand Prix. Standard cups remain available."));
    AddWidget(path, "Enable 8 players", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_MULTIPLAYER_EIGHT)
        .PreFunc(outsideRace)
        .Callback([](WidgetInfo&) { MultiplayerOptions_OnEightChanged(); })
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            "Adds 5P-8P choices to GAME SELECT: move right past 4P. Use the game controls to choose mode, class, characters and cup. "
            "F8 opens the optional PC lobby. Screen layouts automatically fill spare row space."));
    AddWidget(path, "Enable 16 players", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_MULTIPLAYER_SIXTEEN)
        .PreFunc(outsideRace)
        .Callback([](WidgetInfo&) { MultiplayerOptions_OnSixteenChanged(); })
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            "Adds playable 9P-16P choices after 8P in GAME SELECT. Up to 16 humans can race; "
            "unused race slots are filled with CPU bots. Battle supports up to 16 humans, with no bots. Item boxes recover twice as fast in every mode. "
            "Time Trials with bots do not save records or ghosts. Applies to a new race or cup."));
    static const std::unordered_map<int32_t, const char*> displayOptions = {
        {1, "1 screen"}, {2, "2 screens"}, {3, "3 screens"}
    };
    AddWidget(path, "Number of screens", WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_MULTIPLAYER_SCREENS)
        .PreFunc(outsideRace)
        .Options(ComboboxOptions().ComboMap(displayOptions).DefaultIndex(1).Tooltip(
            "At 16 humans: one screen uses 4 rows by 4 columns; two screens use 2 rows by 4 columns each; "
            "three screens split players 6 / 5 / 5 in two rows per screen. "
            "On Windows, the game window spans the selected extended-desktop monitors during races, "
            "then returns to its previous size in the game menu. Configure Windows to extend these displays."));
    AddWidget(path, "Display status", WIDGET_TEXT)
        .PreFunc([](WidgetInfo& info) { info.name = MultiplayerDisplays_Status(); });
    AddWidget(path, "Apply screen layout", WIDGET_BUTTON)
        .Callback([](WidgetInfo&) { MultiplayerDisplays_Refresh(); })
        .Options(ButtonOptions().Tooltip("Re-detect connected displays and apply the selected layout during a race."));
    AddWidget(path, "Enable bots in 3+ players", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_MULTIPLAYER_BOTS)
        .PreFunc(outsideRace)
        .Callback([](WidgetInfo&) { MultiplayerOptions_OnBotsChanged(); })
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            "Adds Grand Prix with bots to the normal 3/4-player menu. With Enable 8 players on, GP for 5-7 humans also fills the grid to eight. "
            "Changing this option returns to the main game menu. Both multiplayer options can be enabled together."));
    AddWidget(path, "Custom bot count", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_MULTIPLAYER_CUSTOM_BOTS)
        .PreFunc(outsideRace)
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            "Set the number of CPU opponents for the next local Grand Prix or VS race."));
    AddWidget(path, "CPU opponents: %d", WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_MULTIPLAYER_BOT_COUNT)
        .PreFunc([](WidgetInfo& info) {
            outsideRace(info);
            if (!CVarGetInteger(CVAR_MULTIPLAYER_CUSTOM_BOTS, 1)) {
                info.options->disabled = true;
                info.options->disabledTooltip = "Enable Custom bot count first.";
            }
        })
        .Options(IntSliderOptions().Min(0).Max(NUM_RACERS - 1).Step(1).DefaultValue(20).Tooltip(
            "Enable 16 players to allow up to 64 total racers with a custom bot count. "
            "Grand Prix keeps at least three racers for the podium."));
    AddWidget(path, "Turn AFK players into bots after X seconds", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_AFK_BOTS)
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            "Temporarily auto-play an inactive human player's kart. Any held button or stick input outside the dead zone "
            "immediately gives control back. Counts active gameplay only; countdowns, pauses and results do not count. "
            "Race modes use the CPU driver; Battle uses basic opponent-seeking steering and item use. Applies immediately and is saved."))
        .PostFunc([](WidgetInfo&) {
            static int seconds = 5;
            static bool editing = false;
            if (!editing) seconds = std::clamp(CVarGetInteger(CVAR_AFK_SECONDS, 5), 1, 86400);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.f);
            ImGui::InputInt(MenuLanguage::Tr("AFK timeout (seconds)"), &seconds, 0, 0);
            const bool active = ImGui::IsItemActive();
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                seconds = std::clamp(seconds, 1, 86400);
                CVarSetInteger(CVAR_AFK_SECONDS, seconds);
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            }
            editing = active;
        });
    AddWidget(path, "Enable race bomb karts (3+ players)", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_MULTIPLAYER_RACE_BOMBS)
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            "Turn the bomb-kart obstacles on race tracks on or off for three or more human players. "
            "Applies immediately and is saved. Eliminated-player bombs in Battle are controlled by the normal Battle rules."));
    AddWidget(path, "Options are saved. Move right past 4P in GAME SELECT for 5P-8P, then past 8P for 9P-16P. "
                    "Enable 16 players supports up to 16 humans in Grand Prix and VS, with bots in unused slots. "
                    "Battle keeps its current player count. With 16 players off, the Grand Prix bots option fills to eight.", WIDGET_TEXT);
    AddWidget(path, "Visibility", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Enable Luigi Raceway video screen in multiplayer", WIDGET_CVAR_CHECKBOX)
        .CVar("gMultiplayer.LuigiRacewayScreen")
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            "Show live gameplay on Luigi Raceway's trackside video billboard in multiplayer. "
            "Turn off to restore the blank multiplayer screen. Applies immediately and is saved."));
    const auto minimapNumberEntry = [](WidgetInfo& info) {
        const auto options = std::static_pointer_cast<IntSliderOptions>(info.options);
        struct NumericState { int value = 0; bool editing = false; };
        static std::unordered_map<std::string, NumericState> states;
        auto& state = states[info.cVar];
        if (!state.editing) state.value = CVarGetInteger(info.cVar, options->defaultValue);
        ImGui::PushID(info.cVar);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.f);
        ImGui::InputInt(MenuLanguage::Tr("Numeric value (%)"), &state.value, 0, 0);
        const bool active = ImGui::IsItemActive();
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            state.value = std::clamp(state.value, options->min, options->max);
            CVarSetInteger(info.cVar, state.value);
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        }
        state.editing = active;
        ImGui::PopID();
    };
    AddWidget(path, "Minimap size: %d%%", WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_MINIMAP_SIZE)
        .Options(IntSliderOptions().Min(10).Max(300).Step(5).DefaultValue(85).Tooltip(
            "Scale the course/arena minimap and its player markers. 100% keeps the normal size. "
            "Drag the slider or type a percentage below, then press Enter or click away. Applies immediately and is saved."))
        .PreFunc([](WidgetInfo& info) {
            std::static_pointer_cast<IntSliderOptions>(info.options)->flags = ImGuiSliderFlags_AlwaysClamp;
        })
        .PostFunc(minimapNumberEntry);
    AddWidget(path, "Minimap transparency: %d%%", WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_MINIMAP_TRANSPARENCY)
        .Options(IntSliderOptions().Min(0).Max(100).Step(5).DefaultValue(25).Tooltip(
            "Fade the entire course/arena minimap, including player markers and finish line. "
            "0% is opaque; 100% hides it. Drag the slider or enter a percentage below. Applies immediately and is saved."))
        .PreFunc([](WidgetInfo& info) {
            std::static_pointer_cast<IntSliderOptions>(info.options)->flags = ImGuiSliderFlags_AlwaysClamp;
        })
        .PostFunc(minimapNumberEntry);
    AddWidget(path, "Racer render distance: %dx", WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_RACER_RENDER_DISTANCE)
        .Options(IntSliderOptions().Min(1).Max(5).Step(1).DefaultValue(2).Tooltip(
            "Keep human and CPU racers visible farther away. 1x restores the original racer visibility check; "
            "2x-5x extend the range and prevent early culling at wide screen edges. "
            "Applies immediately to Grand Prix, VS and Battle for any player count, and is saved. "
            "Higher settings can reduce performance. Track scenery keeps its normal visibility rules."));
#ifdef _WIN32
    AddSidebarEntry("Multiplayer", "Extra racers", 1);
    WidgetPath extraRacers = { "Multiplayer", "Extra racers", SECTION_COLUMN_1 };
    AddWidget(extraRacers, "Use imported racers for CPU", WIDGET_CVAR_CHECKBOX)
        .CVar("gExtraRacers.IncludeCPU")
        .PreFunc(outsideRace)
        .Options(CheckboxOptions().DefaultValue(true).Tooltip("Mix imported racers into local Grand Prix and VS grids."));
    AddWidget(extraRacers, "Import racer and voice packs in Mods, then restart the game.", WIDGET_TEXT);

    AddSidebarEntry("Multiplayer", "Diagnostics", 1);
    path = { "Multiplayer", "Diagnostics", SECTION_COLUMN_1 };
    AddWidget(path, "Detailed crash logging", WIDGET_CVAR_CHECKBOX)
        .CVar("gDiagnostics.DetailedCrashLogging")
        .Options(CheckboxOptions().DefaultValue(false).Tooltip(
            "Records race state every quarter second and starts a separate Windows crash monitor. "
            "Captures thread stacks and memory even for failures that bypass the game's crash handler. "
            "Applies immediately and is saved. Turn it off after reproducing the crash."));
    AddWidget(path, "Enable this before starting the race, then reproduce the crash. "
                    "Reports, memory dumps and race snapshots are saved in the game's logs folder. "
                    "The game may pause briefly while the crash dump is written.", WIDGET_TEXT);
    AddWidget(path, "Crash monitor status", WIDGET_TEXT)
        .PreFunc([](WidgetInfo& info) { info.name = CrashMonitor_Status(); });
    AddWidget(path, "Open crash logs folder", WIDGET_BUTTON)
        .Callback([](WidgetInfo&) {
            const auto directory = std::filesystem::absolute(Ship::Context::GetPathRelativeToAppDirectory("logs"));
            SDL_OpenURL(std::string("file:///" + directory.string()).c_str());
        })
        .Options(ButtonOptions().Size(Sizes::Inline));
#endif
}

void PortMenu::AddEnhancements() {
    AddMenuEntry("Enhancements", "gSettings.Menu.EnhancementsSidebarSection");
    WidgetPath path = { "Enhancements", "General", SECTION_COLUMN_1 };
    AddSidebarEntry("Enhancements", "General", 3);
    AddWidget(path, "No multiplayer feature cuts", WIDGET_CVAR_CHECKBOX)
        .CVar("gMultiplayerNoFeatureCuts")
        .Options(CheckboxOptions().Tooltip("Allows full train and jumbotron in multiplayer, etc."));
    AddWidget(path, "Widescreen portrait spacing", WIDGET_CVAR_CHECKBOX)
        .CVar("gBetterResultPortraits")
        .Options(CheckboxOptions().Tooltip("Alters result portrait spacing for better aesthetics on widescreen"));
    AddWidget(path, "No Level of Detail (LOD)", WIDGET_CVAR_CHECKBOX)
        .CVar("gDisableLod")
        .Options(CheckboxOptions().Tooltip(
            "Disable Level of Detail (LOD) to avoid models using lower poly versions at a distance"));
    AddWidget(path, "Disable Culling", WIDGET_CVAR_CHECKBOX)
        .CVar("gNoCulling")
        .Options(CheckboxOptions().Tooltip("Disable original culling of mk64"));
    AddWidget(path, "Disable Rubberbanding", WIDGET_CVAR_CHECKBOX)
        .CVar("gDisableRubberbanding")
        .Options(CheckboxOptions().Tooltip("Disable rubberbanding in the game."));
    AddWidget(path, "Far Frustrum", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar("gFarFrustrum")
        .PreFunc([](WidgetInfo& info) { info.isHidden = !CVarGetInteger("gNoCulling", 0); })
        .Options(FloatSliderOptions()
                     .Min(0.0f)
                     .Max(10000.0f)
                     .DefaultValue(10000.0f)
                     .Tooltip("Say how Far the Frustrum are when 'Disable Culling' are enable")
                     .Step(10.0f));
    AddWidget(path, "Enable Custom CC", WIDGET_CVAR_CHECKBOX).CVar("gEnableCustomCC");
    AddWidget(path, "Custom CC", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar("gCustomCC")
        .PreFunc([](WidgetInfo& info) { info.isHidden = !CVarGetInteger("gEnableCustomCC", 0); })
        .Options(FloatSliderOptions().Min(0.0f).Max(1000.0f).DefaultValue(150.0f).Step(10.0f));

    AddWidget(path, "Enable Digital Speedometer", WIDGET_CVAR_CHECKBOX)
        .CVar("gEnableDigitalSpeedometer")
        .Options(CheckboxOptions().Tooltip("Welcome to the modern era"));

    AddWidget(path, "Improved CPU AI", WIDGET_CVAR_CHECKBOX)
        .CVar("gImprovedCPU")
        .Options(CheckboxOptions().DefaultValue(false)
            .Tooltip("Improves CPU driving on every race track, reduces artificial braking and removes inappropriate Mario Raceway scripts on Amped Up tracks. Independent of CPU difficulty. Change between races."))
        .PreFunc([](WidgetInfo& info) {
            info.options->disabled = !MultiplayerOptions_CanChange();
            info.options->disabledTooltip = "Change between races.";
        });

    AddWidget(path, "CPU difficulty: %d%%", WIDGET_CVAR_SLIDER_INT)
        .CVar("gCPUDifficultyPercent")
        .Options(IntSliderOptions().Min(100).Max(500).Step(5).DefaultValue(100)
            .Tooltip("100% is original CPU difficulty. Each additional 100% adds 10% target speed and speed limit, and 25% acceleration. Items are used more frequently. Applies during races."))
        .PreFunc([](WidgetInfo& info) {
            std::static_pointer_cast<IntSliderOptions>(info.options)->flags = ImGuiSliderFlags_AlwaysClamp;
            if (CVarGetInteger("gCPUDifficultyPercent", -1) == -1) {
                CVarSetInteger("gCPUDifficultyPercent", CVarGetInteger("gHarderCPU", 0) ? 150 : 100);
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            }
        });

    AddWidget(path, "Show Spaghetti version", WIDGET_CVAR_CHECKBOX)
        .CVar("gShowSpaghettiVersion")
        .Options(CheckboxOptions().Tooltip("Show the Spaghetti Kart version on the Mario Kart menu").DefaultValue(true));

    AddWidget(path, "Enable Look Behind Camera", WIDGET_CVAR_CHECKBOX)
        .CVar("gLookBehind")
        .Options(CheckboxOptions().Tooltip("Press C-Left to look behind you"));
    AddWidget(path, "Camera always stays in front of walls", WIDGET_CVAR_CHECKBOX)
        .CVar("gCameraStayInFrontOfWalls")
        .Options(CheckboxOptions().DefaultValue(false).Tooltip(
            "Moves the gameplay camera closer to the kart when track geometry blocks it. "
            "Returns to normal distance as the wall clears. Applies to every player's normal and look-behind camera."));
    AddWidget(path, "Fix Visuals", WIDGET_CVAR_CHECKBOX)
        .CVar("gFixVisuals")
        .Options(CheckboxOptions().Tooltip("Fixes the second last lamp glow in Banshee Boardwalk"));

    AddRulesets();

    path = { "Enhancements", "Bonus", SECTION_COLUMN_1 };
    AddSidebarEntry("Enhancements", "Bonus", 2);
    AddWidget(path, "Test items with L", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ITEM_TEST_CYCLE)
        .Options(CheckboxOptions().DefaultValue(true)
            .Tooltip("Tap L to select the next enabled item without a box. Z uses it normally. Disabled in Time Trials."));
    AddWidget(path, "Unlimited bonus with hold L", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ITEM_TEST_UNLIMITED)
        .Options(CheckboxOptions().DefaultValue(true)
            .Tooltip("Hold L for one second to toggle unlimited use of your selected bonus. Tap L to change it. A red item border indicates unlimited mode."));
    AddWidget(path, "Instant item box respawn", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ITEM_BOX_INSTANT)
        .Options(CheckboxOptions().DefaultValue(false)
            .Tooltip("Keep boxes ready for the next kart. Each player gets one pickup per pass."));
    AddWidget(path, "Customize bonuses", WIDGET_CUSTOM)
        .CustomFunction([](WidgetInfo&) {
            struct Option {
                const char* label;
                const char* key;
                int minimum;
                int maximum;
                int defaultValue;
                bool floatPercent = false; // Preserve existing multiplier CVars and saved settings.
            };
            const auto group = [](const char* title, std::initializer_list<Option> options) {
                if (!ImGui::CollapsingHeader(MenuLanguage::Tr(title))) return;
                ImGui::PushID(title);
                bool changed = false;
                for (const auto& option : options) {
                    ImGui::PushID(option.key);
                    int value = std::clamp(option.floatPercent
                        ? static_cast<int>(CVarGetFloat(option.key, option.defaultValue / 100.0f) * 100.0f + 0.5f)
                        : CVarGetInteger(option.key, option.defaultValue),
                        option.minimum, option.maximum);
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(MenuLanguage::Tr(option.label));
                    const float controlColumn = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x * 0.53f;
                    if (ImGui::CalcTextSize(MenuLanguage::Tr(option.label)).x + ImGui::GetStyle().ItemSpacing.x
                        <= ImGui::GetContentRegionAvail().x * 0.53f) ImGui::SameLine(controlColumn);
                    bool edited;
                    if (option.maximum == 1) {
                        bool enabled = value != 0;
                        edited = ImGui::Checkbox("##value", &enabled);
                        value = enabled;
                    } else {
                        ImGui::SetNextItemWidth(-1.0f);
                        edited = ImGui::SliderInt("##value", &value, option.minimum, option.maximum);
                    }
                    if (edited) {
                        if (option.floatPercent) CVarSetFloat(option.key, value / 100.0f);
                        else CVarSetInteger(option.key, value);
                        changed = true;
                    }
                    ImGui::PopID();
                }
                if (ImGui::Button(MenuLanguage::Tr("Reset this bonus"))) {
                    for (const auto& option : options) {
                        if (option.floatPercent) CVarSetFloat(option.key, option.defaultValue / 100.0f);
                        else CVarSetInteger(option.key, option.defaultValue);
                    }
                    changed = true;
                }
                if (changed) Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
                ImGui::PopID();
            };
            group("Mushroom", {
                {"Boost power (percent)", CVAR_ITEM_POWER_BOOST, 100, 1000, 100, true},
                {"Boost duration (percent)", CVAR_ITEM_POWER_BOOST_TIME, 100, 500, 100, true},
            });
            group("Star", {
                {"Duration (percent)", CVAR_ITEM_POWER_STAR_TIME, 100, 500, 100, true},
                {"Speed (percent)", BONUS_CFG_STAR_SPEED},
            });
            group("Lightning", {
                {"Duration (percent)", BONUS_CFG_LIGHTNING_TIME},
                {"Remaining propulsion (percent)", BONUS_CFG_LIGHTNING_PROPULSION},
                {"Miniature karts", CVAR_ITEM_LIGHTNING_MINI, 0, 1, 0},
            });
            group("Fake item box", {
                {"Size (percent)", BONUS_CFG_FAKE_SIZE},
                {"Lifetime (seconds, 0 = unlimited)", BONUS_CFG_FAKE_LIFE},
                {"Impact power (percent)", BONUS_CFG_FAKE_IMPACT},
            });
            group("Giant banana", {
                {"Bananas released", BONUS_CFG_GIANT_BANANA},
            });
            group("Giant green shell", {
                {"Size", BONUS_CFG_SHELL_SIZE},
                {"Hits before breaking", BONUS_CFG_SHELL_HITS},
            });
            group("Green shell scatter", {
                {"Shell count", BONUS_CFG_SCATTER_COUNT},
                {"Arc (degrees)", BONUS_CFG_SCATTER_ARC},
            });
            group("Green shell burst", {
                {"Shell count", BONUS_CFG_BURST_COUNT},
                {"Salvo interval (frames)", BONUS_CFG_BURST_INTERVAL},
                {"Cone angle (degrees)", BONUS_CFG_BURST_CONE},
            });
            group("Kamehameha", {
                {"Charge time (percent)", BONUS_CFG_KAME_CHARGE},
                {"Beam duration (percent)", BONUS_CFG_KAME_DURATION},
                {"Maximum reach", BONUS_CFG_KAME_RANGE},
                {"Beam width (percent)", BONUS_CFG_KAME_WIDTH},
                {"Impact power (percent)", BONUS_CFG_KAME_IMPACT},
            });
            group("Freight train", {
                {"Maximum active trains", BONUS_CFG_TRAIN_ACTIVE},
                {"Speed", BONUS_CFG_TRAIN_SPEED},
                {"Zigzag amplitude", BONUS_CFG_TRAIN_SWAY},
                {"Drop bombs", BONUS_CFG_TRAIN_BOMBS},
                {"Minimum bomb cooldown (frames)", BONUS_CFG_TRAIN_INTERVAL},
            });
            group("Thwomp", {
                {"Follow time (frames)", BONUS_CFG_THWOMP_FOLLOW},
                {"Ground hold (frames)", BONUS_CFG_THWOMP_HOLD},
            });
            group("Bob-omb", {
                {"Fuse (frames)", BONUS_CFG_BOMB_FUSE},
                {"Forward throw power (percent)", BONUS_CFG_BOMB_THROW},
                {"Blast radius", BONUS_CFG_BOMB_RADIUS},
                {"Explosion size (percent)", BONUS_CFG_BOMB_VISUAL},
            });
        });
    path.column = SECTION_COLUMN_2;
    AddWidget(path, "Hit launch height: x%.1f", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_ITEM_POWER_HIT_LAUNCH)
        .Options(FloatSliderOptions().Min(1.0f).Max(ITEM_POWER_HIT_LAUNCH_MAX).Step(0.5f).DefaultValue(1.0f).Format("%.1f").Tooltip(
            "Multiplies how high a racer is thrown when hit by a shell, a mole or a star. "
            "The game caps the launch speed, so the largest values may plateau."));
    AddWidget(path, "Boo invisibility: x%.1f", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_ITEM_POWER_BOO_TIME)
        .Options(FloatSliderOptions().Min(1.0f).Max(ITEM_POWER_BOO_TIME_MAX).Step(0.5f).DefaultValue(1.0f).Format("%.1f")
            .Tooltip("Stay invisible longer after using Boo."));
    constexpr std::pair<const char*, const char*> shellSpeeds[] = {
        { "Green shell speed: x%.1f", CVAR_GREEN_SHELL_SPEED },
        { "Red shell speed: x%.1f", CVAR_RED_SHELL_SPEED },
        { "Blue shell speed: x%.1f", CVAR_BLUE_SHELL_SPEED },
    };
    for (const auto& [label, cvar] : shellSpeeds) {
        AddWidget(path, label, WIDGET_CVAR_SLIDER_FLOAT).CVar(cvar)
            .Options(FloatSliderOptions().Min(SHELL_SPEED_MIN).Max(SHELL_SPEED_MAX).Step(0.1f)
                .DefaultValue(1.0f).Format("%.1f"));
    }
    AddWidget(path, "Red shells follow the track", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_RED_SHELL_GUIDANCE)
        .Options(CheckboxOptions().DefaultValue(false)
            .Tooltip("Follow track waypoints in races and aim directly only when close to the target."));
    AddWidget(path, "Maximum live shells: %d", WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_SHELL_LIMIT)
        .Options(IntSliderOptions().Min(SHELL_LIMIT_MIN).Max(SHELL_LIMIT_MAX).DefaultValue(SHELL_LIMIT_DEFAULT)
            .Tooltip("Includes fired, held and orbiting shells. At the limit, the oldest fired shells make room."));
    AddWidget(path, "Deadly red shells", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_DEADLY_RED_SHELLS)
        .Options(CheckboxOptions().DefaultValue(true)
            .Tooltip("Red shells can chase airborne racers and restart a low or high tumble on every hit. Star and Boo still protect. Race modes only."));
    AddWidget(path, "Maximum bananas on track: %d", WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_BANANA_LIMIT)
        .Options(IntSliderOptions().Min(BANANA_LIMIT_MIN).Max(BANANA_LIMIT_MAX).DefaultValue(BANANA_LIMIT_DEFAULT)
            .Tooltip("Limits bananas resting on the track. Oldest ground bananas are removed first; held items and bunches are protected."));
    AddWidget(path, "Full CPU hit physics off-screen", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_CPU_IMPACT_PHYSICS)
        .Options(CheckboxOptions().DefaultValue(true)
            .Tooltip("CPU karts tumble and get knocked into the air even when no camera is looking at them."));
    AddWidget(path, "Pinball green shells", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ITEM_GREEN_SHELL_PINBALL)
        .Options(CheckboxOptions().DefaultValue(true).Tooltip("Green shells speed up when they bounce off walls."));

    path = { "Enhancements", "Bonus selection", SECTION_COLUMN_1 };
    AddSidebarEntry("Enhancements", "Bonus selection", 3);
    menuEntries.at("Enhancements").sidebars.at("Bonus selection").layout = SidebarLayout::CheckboxGrid;
    AddWidget(path, "Choose which items can be awarded. Applies to players and CPU draws.", WIDGET_TEXT);
    AddWidget(path, "Enable all items", WIDGET_BUTTON)
        .Options(ButtonOptions().Size(Sizes::Inline))
        .Callback([](WidgetInfo&) {
            for (s32 item = ITEM_BANANA; item < ITEM_MAX; ++item)
                if (const char* cvar = ItemSelection_CVar(item)) CVarSetInteger(cvar, 1);
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        });
    AddWidget(path, "Disable all items", WIDGET_BUTTON)
        .Options(ButtonOptions().Size(Sizes::Inline))
        .SameLine(true)
        .Callback([](WidgetInfo&) {
            for (s32 item = ITEM_BANANA; item < ITEM_MAX; ++item)
                if (const char* cvar = ItemSelection_CVar(item)) CVarSetInteger(cvar, 0);
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        });
    constexpr std::pair<ITEMS, const char*> items[] = {
        { ITEM_BANANA, "Banana" },
        { ITEM_BANANA_BUNCH, "Banana bunch" },
        { ITEM_GIANT_BANANA, "Giant banana" },
        { ITEM_GIANT_GREEN_SHELL, "Giant green shell" },
        { ITEM_KAMEHAMEHA, "Kamehameha" },
        { ITEM_BONUS_TRAIN, "Freight train" },
        { ITEM_BONUS_THWOMP, "Thwomp" },
        { ITEM_BONUS_BOMB, "Bob-omb" },
        { ITEM_GREEN_SHELL, "Green shell" },
        { ITEM_TRIPLE_GREEN_SHELL, "Five green shells" },
        { ITEM_GREEN_SHELL_SCATTER, "Green shell scatter (10)" },
        { ITEM_GREEN_SHELL_BURST, "Green shell burst (10)" },
        { ITEM_RED_SHELL, "Red shell" },
        { ITEM_TRIPLE_RED_SHELL, "Five red shells" },
        { ITEM_BLUE_SPINY_SHELL, "Blue shell" },
        { ITEM_THUNDERBOLT, "Lightning" },
        { ITEM_FAKE_ITEM_BOX, "Fake item box" },
        { ITEM_STAR, "Star" },
        { ITEM_BOO, "Boo" },
        { ITEM_MUSHROOM, "Mushroom" },
        { ITEM_DOUBLE_MUSHROOM, "Double mushrooms" },
        { ITEM_TRIPLE_MUSHROOM, "Triple mushrooms" },
        { ITEM_SUPER_MUSHROOM, "Golden mushroom duration" },
    };
    path.column = SECTION_COLUMN_2;
    for (const auto& [item, label] : items) {
        AddWidget(path, item == ITEM_SUPER_MUSHROOM ? "Golden mushroom" : label, WIDGET_CVAR_CHECKBOX)
            .CVar(ItemSelection_CVar(item))
            .Options(CheckboxOptions().DefaultValue(true)
                .Tooltip("Unchecked items cannot be drawn or selected with L. Items already in an inventory can finish normally."));
    }

    path = { "Enhancements", "Bonus distribution", SECTION_COLUMN_1 };
    AddSidebarEntry("Enhancements", "Bonus distribution", 2);
    AddWidget(path, "Bonus distribution", WIDGET_CUSTOM)
        .CustomFunction([](WidgetInfo&) {
            const char* modes[] = {"Classic distribution", "Progressive distribution",
                "Balanced distribution", "Chaotic distribution", "Custom distribution"};
            int mode = std::clamp(CVarGetInteger("gItemDistribution.Mode", 1), 0, 4);
            bool changed = false;
            ImGui::TextUnformatted(MenuLanguage::Tr("Distribution mode"));
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::BeginCombo("##distribution", MenuLanguage::Tr(modes[mode]))) {
                for (int i = 0; i < 5; ++i) {
                    if (ImGui::Selectable(MenuLanguage::Tr(modes[i]), mode == i)) {
                        mode = i;
                        CVarSetInteger("gItemDistribution.Mode", mode);
                        changed = true;
                    }
                    if (mode == i) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            if (mode != 0) {
                bool regulate = CVarGetInteger("gItemDistribution.Regulate", 1) != 0;
                if (ImGui::Checkbox(MenuLanguage::Tr("Regulate powerful bonuses"), &regulate)) {
                    CVarSetInteger("gItemDistribution.Regulate", regulate);
                    changed = true;
                }
            }
            if (mode == 4) {
                ImGui::TextWrapped("%s", MenuLanguage::Tr("Relative bonus weights (0 = disabled; 100 = normal)"));
                const std::pair<int, const char*> weights[] = {
                    {ITEM_BANANA, "Banana"}, {ITEM_BANANA_BUNCH, "Banana bunch"},
                    {ITEM_GIANT_BANANA, "Giant banana"}, {ITEM_GIANT_GREEN_SHELL, "Giant green shell"},
                    {ITEM_KAMEHAMEHA, "Kamehameha"}, {ITEM_BONUS_TRAIN, "Freight train"},
                    {ITEM_BONUS_THWOMP, "Thwomp"}, {ITEM_BONUS_BOMB, "Bob-omb"},
                    {ITEM_GREEN_SHELL, "Green shell"}, {ITEM_TRIPLE_GREEN_SHELL, "Five green shells"},
                    {ITEM_GREEN_SHELL_SCATTER, "Green shell scatter (10)"}, {ITEM_GREEN_SHELL_BURST, "Green shell burst (10)"},
                    {ITEM_RED_SHELL, "Red shell"}, {ITEM_TRIPLE_RED_SHELL, "Five red shells"},
                    {ITEM_BLUE_SPINY_SHELL, "Blue shell"}, {ITEM_THUNDERBOLT, "Lightning"},
                    {ITEM_FAKE_ITEM_BOX, "Fake item box"}, {ITEM_STAR, "Star"}, {ITEM_BOO, "Boo"},
                    {ITEM_MUSHROOM, "Mushroom"}, {ITEM_DOUBLE_MUSHROOM, "Double mushrooms"},
                    {ITEM_TRIPLE_MUSHROOM, "Triple mushrooms"}, {ITEM_SUPER_MUSHROOM, "Golden mushroom"}
                };
                for (const auto& entry : weights) {
                    const std::string key = "gItemWeight." + std::to_string(entry.first);
                    int weight = std::clamp(CVarGetInteger(key.c_str(), 100), 0, 300);
                    ImGui::PushID(entry.first);
                    ImGui::TextUnformatted(MenuLanguage::Tr(entry.second));
                    ImGui::SetNextItemWidth(-1.0f);
                    if (ImGui::SliderInt("##weight", &weight, 0, 300, "%d%%")) {
                        CVarSetInteger(key.c_str(), weight);
                        changed = true;
                    }
                    ImGui::PopID();
                }
                if (ImGui::Button(MenuLanguage::Tr("Reset bonus weights"))) {
                    for (const auto& entry : weights) {
                        const std::string key = "gItemWeight." + std::to_string(entry.first);
                        CVarSetInteger(key.c_str(), 100);
                    }
                    changed = true;
                }
            }
            if (changed) Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        });

    path = { "Enhancements", "Cheats", SECTION_COLUMN_1 };
    AddSidebarEntry("Enhancements", "Cheats", 3);
    AddWidget(path, "Skip to Grand Prix finale", WIDGET_BUTTON)
        .PreFunc([](WidgetInfo& info) {
            info.options->disabled = !LocalMP_CanSkipGrandPrixFinale();
            info.options->disabledTooltip = "Start a Grand Prix with 3 to 16 human players first.";
        })
        .Callback([](WidgetInfo&) { LocalMP_SkipGrandPrixFinale(); })
        .Options(ButtonOptions().Tooltip(
            "Skip directly to the award ceremony using current cup points. Equal points use controller order. "
            "Works in 3-16 player Grand Prix, with or without bots. Does not award saved trophies."));
    AddWidget(path, "All tracks completed", WIDGET_CVAR_CHECKBOX)
        .CVar("gAllTracksCompleted")
        .Options(CheckboxOptions().Tooltip(
            "Shows gold in all cups and unlocks Mirror mode and the alternate background while enabled. "
            "Disable to use your actual saved progress. Return to the title/main menu to refresh the background."));
    AddWidget(path, "Moon Jump", WIDGET_CVAR_CHECKBOX).CVar("gEnableMoonJump");
    AddWidget(path, "Disable Wall Collision", WIDGET_CVAR_CHECKBOX)
        .CVar("gNoWallColision")
        .Options(CheckboxOptions().Tooltip("Disable wall collision."));
    AddWidget(path, "Min Height", WIDGET_CVAR_SLIDER_FLOAT)
        .CVar("gMinHeight")
        .PreFunc([](WidgetInfo& info) { info.isHidden = !CVarGetInteger("gNoWallColision", 0); })
        .Options(FloatSliderOptions().Min(-50.0f).Max(50.0f).DefaultValue(0.0f).Tooltip(
            "When Disable Wall Collision are enable what is the minimal height you can get."));
}

#ifdef __SWITCH__
static const std::unordered_map<int32_t, const char*> switchCPUProfiles = {
    { Ship::SwitchProfiles::MAXIMUM, "Maximum Performance" },
    { Ship::SwitchProfiles::HIGH, "High Performance" },
    { Ship::SwitchProfiles::BOOST, "Boost Performance" },
    { Ship::SwitchProfiles::STOCK, "Stock Performance" },
    { Ship::SwitchProfiles::POWERSAVINGM1, "Powersaving Mode 1" },
    { Ship::SwitchProfiles::POWERSAVINGM2, "Powersaving Mode 2" },
    { Ship::SwitchProfiles::POWERSAVINGM3, "Powersaving Mode 3" }
};
#endif

void PortMenu::AddRulesets() {
    WidgetPath path = { "Enhancements", "Rulesets", SECTION_COLUMN_1 };
    AddSidebarEntry("Enhancements", "Rulesets", 3);

    AddWidget(path, "Race rules", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Unique Character Selections", WIDGET_CVAR_CHECKBOX)
        .CVar("gUniqueCharacterSelections")
        .Options(CheckboxOptions()
          .Tooltip(
            "Require different characters in the normal 2-4 player menu. Off by default so players can share a character, like expanded multiplayer.")
          .DefaultValue(false)
        );
    AddWidget(path, "No Itemboxes", WIDGET_CVAR_CHECKBOX)
        .CVar("gDisableItemboxes")
        .Options(CheckboxOptions().Tooltip(
            "Prevents Itemboxes from spawning"));
    AddWidget(path, "All Thwomps are Marty", WIDGET_CVAR_CHECKBOX)
        .CVar("gAllThwompsAreMarty")
        .Options(CheckboxOptions().Tooltip(
            "All Thwomps are Marty"));
    AddWidget(path, "All Bomb Karts in Chase Mode", WIDGET_CVAR_CHECKBOX)
        .CVar("gAllBombKartsChase")
        .Options(CheckboxOptions().Tooltip(
            "These karts will chase you!!!"));
    AddWidget(path, "Get the trophies!", WIDGET_CVAR_CHECKBOX)
        .CVar("gGoFish")
        .Options(CheckboxOptions().Tooltip(
            "Collect as many trophies as you can. Racer with the most trophies wins!"));
    AddWidget(path, "Shells Shoot Straight", WIDGET_CVAR_CHECKBOX)
        .CVar("gShellsShootStraight")
        .Options(CheckboxOptions().Tooltip("Fixes a logic bug in the game code. No evidence if this is intended gameplay or not."));
    path.column = SECTION_COLUMN_2;
    AddWidget(path, "Track dimensions", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Track X Stretch", WIDGET_SLIDER_FLOAT)
        .ValuePointer(&gVtxStretch[0])
        .Options(UIWidgets::FloatSliderOptions().Min(0.1f).Max(10.0f).Step(0.1f).Format("%.2f"));
    AddWidget(path, "Track Y Stretch", WIDGET_SLIDER_FLOAT)
        .ValuePointer(&gVtxStretch[1])
        .Options(UIWidgets::FloatSliderOptions().Min(0.1f).Max(10.0f).Step(0.1f).Format("%.2f"));
    AddWidget(path, "Track Z Stretch", WIDGET_SLIDER_FLOAT)
        .ValuePointer(&gVtxStretch[2])
        .Options(UIWidgets::FloatSliderOptions().Min(0.1f).Max(10.0f).Step(0.1f).Format("%.2f"));

    path.column = SECTION_COLUMN_3;
    AddWidget(path, "Vehicles", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Captrain EURO 4001", WIDGET_CVAR_CHECKBOX)
        .CVar("gCaptrainEuro4001")
        .Options(CheckboxOptions().DefaultValue(true)
            .Tooltip("Use the extended Captrain EURO 4001 with covered Vittel freight wagons and no tender. Switch off to restore the original train. Applies on the next race."));
    AddWidget(path, "Trains", WIDGET_CVAR_SLIDER_INT)
        .CVar("gNumTrains")
        .Options(UIWidgets::IntSliderOptions().Min(0).Max(19).Step(1).DefaultValue(2));
    AddWidget(path, "Carriages", WIDGET_CVAR_SLIDER_INT)
        .CVar("gNumCarriages")
        .Options(UIWidgets::IntSliderOptions().Min(0).Max(74).Step(1).DefaultValue(5));
    AddWidget(path, "Train has a tender", WIDGET_CVAR_CHECKBOX)
        .CVar("gHasTender")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(1)
        .Tooltip("This option is only valid if there are no carriages on the train"));

    AddWidget(path, "Trucks", WIDGET_CVAR_SLIDER_INT)
        .CVar("gNumTrucks")
        .Options(UIWidgets::IntSliderOptions().Min(0).Max(50).Step(1).DefaultValue(7));
    AddWidget(path, "Buses", WIDGET_CVAR_SLIDER_INT)
        .CVar("gNumBuses")
        .Options(UIWidgets::IntSliderOptions().Min(0).Max(50).Step(1).DefaultValue(7));
    AddWidget(path, "Tanker Trucks", WIDGET_CVAR_SLIDER_INT)
        .CVar("gNumTankerTrucks")
        .Options(UIWidgets::IntSliderOptions().Min(0).Max(50).Step(1).DefaultValue(7));
    AddWidget(path, "Cars", WIDGET_CVAR_SLIDER_INT)
        .CVar("gNumCars")
        .Options(UIWidgets::IntSliderOptions().Min(0).Max(50).Step(1).DefaultValue(7));
}

void PortMenu::AddDevTools() {
    AddMenuEntry("Developer", "gSettings.Menu.DevToolsSidebarSection");
    AddSidebarEntry("Developer", "General", 3);
    WidgetPath path = { "Developer", "General", SECTION_COLUMN_1 };
#ifdef __SWITCH__
    AddWidget(path, "Switch CPU Profile", WIDGET_CVAR_COMBOBOX)
        .CVar("gSwitchPerfMode")
        .Options(ComboboxOptions()
                     .Tooltip("Switches the CPU profile to a different one")
                     .ComboMap(switchCPUProfiles)
                     .DefaultIndex(Ship::SwitchProfiles::STOCK))
        .Callback([](WidgetInfo& info) { Ship::Switch::ApplyOverclock(); });
#endif
    AddWidget(path, "Popout Menu", WIDGET_CVAR_CHECKBOX)
        .CVar("gSettings.Menu.Popout")
        .Options(CheckboxOptions().Tooltip("Changes the menu display from overlay to windowed."));
    AddWidget(path, "Debug Mode", WIDGET_CVAR_CHECKBOX)
        .CVar("gEnableDebugMode")
        .Callback([](WidgetInfo& info) {
            SPDLOG_INFO(CVarGetInteger("gEnableDebugMode", 0) == 0 ? "Debug Mode deactivated" : "Debug Mode activated");
        })
        .Options(CheckboxOptions().Tooltip("Enables Debug Mode."));
    AddWidget(path, "Modify Interpolation Target FPS", WIDGET_CVAR_CHECKBOX)
        .CVar("gModifyInterpolationTargetFPS")
        .Options(CheckboxOptions().Tooltip("For testing frame interpolation."));
    AddWidget(path, "Interpolation Target FPS", WIDGET_CVAR_SLIDER_INT)
        .CVar("gInterpolationTargetFPS")
        .PreFunc([](WidgetInfo& info) { info.isHidden = !CVarGetInteger("gModifyInterpolationTargetFPS", 0); })
        .Options(IntSliderOptions()
                     .Tooltip("Sets the target FPS for interpolation. When Modify Interpolation Target FPS are enable")
                     .Min(15)
                     .Max(MAX_FPS)
                     .DefaultValue(60));
    AddWidget(path, "Render Collision", WIDGET_CVAR_CHECKBOX)
        .CVar("gRenderCollisionMesh")
        .Options(CheckboxOptions().Tooltip("Draws the collision mesh instead of the track mesh"));

    AddSceneVisibility();

    path = { "Developer", "Gfx Debugger", SECTION_COLUMN_1 };
    AddSidebarEntry("Developer", "Gfx Debugger", 1);
    AddWidget(path, "Popout Gfx Debugger", WIDGET_WINDOW_BUTTON)
        .CVar("gGfxDebuggerEnabled")
        .Options(ButtonOptions().Tooltip(
            "Enables the Gfx Debugger window, allowing you to input commands. Type help for some examples"))
        .WindowName("GfxDebuggerWindow");

    path = { "Developer", "Stats", SECTION_COLUMN_1 };
    AddSidebarEntry("Developer", "Stats", 1);
    AddWidget(path, "Popout Stats", WIDGET_WINDOW_BUTTON)
        .CVar("gStatsEnabled")
        .Options(ButtonOptions().Tooltip(
            "Shows the stats window, with your FPS and frametimes, and the OS you're playing on"))
        .WindowName("Stats");

    path = { "Developer", "Console", SECTION_COLUMN_1 };
    AddSidebarEntry("Developer", "Console", 1);
    AddWidget(path, "Popout Console", WIDGET_WINDOW_BUTTON)
        .CVar("gConsoleEnabled")
        .Options(ButtonOptions().Tooltip(
            "Enables the console window, allowing you to input commands. Type help for some examples"))
        .WindowName("Console");
}

void PortMenu::AddSceneVisibility() {
    WidgetPath path = { "Developer", "Scene Visibility", SECTION_COLUMN_1 };
    AddSidebarEntry("Developer", "Scene Visibility", 1);

    AddWidget(path, "Draw Sky", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawSky")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Sky Actors", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawSkyActors")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Track Geometry", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawTrackGeometry")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Transparent Track", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawTransparentTrack")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Players", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawPlayers")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Item Boxes", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawItemBoxes")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Original Actors", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawCActors")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Rewrite Actors", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawCPPActors")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Static Mesh", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawStaticMeshActors")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Objects", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawObjects")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw Particles", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawParticles")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));

    AddWidget(path, "Draw HUD", WIDGET_CVAR_CHECKBOX)
        .CVar("gDrawHUD")
        .Options(UIWidgets::CheckboxOptions().DefaultValue(true));
}

PortMenu::PortMenu(const std::string& consoleVariable, const std::string& name)
    : Menu(consoleVariable, name, 0, UIWidgets::Colors::LightBlue) {
}

void PortMenu::InitElement() {
    Ship::Menu::InitElement();
    AddSettings();
    AddEnhancements();
    AddMultiplayer();
    AddDevTools();

    if (CVarGetInteger("gSettings.Menu.SidebarSearch", 0)) {
        InsertSidebarSearch();
    }

    for (auto& initFunc : MenuInit::GetInitFuncs()) {
        initFunc();
    }

    disabledMap = {
        { DISABLE_FOR_FREE_CAM_ON,
          { [](disabledInfo& info) -> bool { return CVarGetInteger("gFreecam", 0); }, "Freecam is Enabled" } },
        { DISABLE_FOR_FREE_CAM_OFF,
          { [](disabledInfo& info) -> bool { return !CVarGetInteger("gFreecam", 0); }, "Freecam is Disabled" } },
        { DISABLE_FOR_DEBUG_MODE_OFF,
          { [](disabledInfo& info) -> bool { return !CVarGetInteger("gEnableDebugMode", 0); },
            "Debug Mode is Disabled" } },
        { DISABLE_FOR_NO_VSYNC,
          { [](disabledInfo& info) -> bool {
               return !Ship::Context::GetRawInstance()->GetWindow()->CanDisableVerticalSync();
           },
            "Disabling VSync not supported" } },
        { DISABLE_FOR_NO_WINDOWED_FULLSCREEN,
          { [](disabledInfo& info) -> bool {
               return !Ship::Context::GetRawInstance()->GetWindow()->SupportsWindowedFullscreen();
           },
            "Windowed Fullscreen not supported" } },
        { DISABLE_FOR_NO_MULTI_VIEWPORT,
          { [](disabledInfo& info) -> bool {
               return !Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SupportsViewports();
           },
            "Multi-viewports not supported" } },
        { DISABLE_FOR_NOT_DIRECTX,
          { [](disabledInfo& info) -> bool {
               return Ship::Context::GetRawInstance()->GetWindow()->GetWindowBackend() !=
                      Fast::WindowBackend::FAST3D_DXGI_DX11;
           },
            "Available Only on DirectX" } },
        { DISABLE_FOR_DIRECTX,
          { [](disabledInfo& info) -> bool {
               return Ship::Context::GetRawInstance()->GetWindow()->GetWindowBackend() ==
                      Fast::WindowBackend::FAST3D_DXGI_DX11;
           },
            "Not Available on DirectX" } },
        { DISABLE_FOR_MATCH_REFRESH_RATE_ON,
          { [](disabledInfo& info) -> bool { return CVarGetInteger("gMatchRefreshRate", 0); },
            "Match Refresh Rate is Enabled" } },
        { DISABLE_FOR_ADVANCED_RESOLUTION_ON,
          { [](disabledInfo& info) -> bool { return CVarGetInteger(CVAR_PREFIX_ADVANCED_RESOLUTION ".Enabled", 0); },
            "Advanced Resolution Enabled" } },
        { DISABLE_FOR_VERTICAL_RES_TOGGLE_ON,
          { [](disabledInfo& info) -> bool {
               return CVarGetInteger(CVAR_PREFIX_ADVANCED_RESOLUTION ".VerticalResolutionToggle", 0);
           },
            "Vertical Resolution Toggle Enabled" } },
        { DISABLE_FOR_LOW_RES_MODE_ON,
          { [](disabledInfo& info) -> bool { return CVarGetInteger(CVAR_LOW_RES_MODE, 0); }, "N64 Mode Enabled" } },
        //{ DISABLE_FOR_MULTIPLAYER_CONNECTED,
        //  { CheckNetworkConnected, "Multiplayer Connected"}},
    };
}

void PortMenu::UpdateElement() {
    Ship::Menu::UpdateElement();
}

void PortMenu::Draw() {
    Ship::Menu::Draw();
}

void PortMenu::DrawElement() {
    Ship::Menu::DrawElement();
}
} // namespace GameUI
