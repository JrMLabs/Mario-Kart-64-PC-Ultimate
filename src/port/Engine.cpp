#include "Engine.h"
#include "MultiplayerDisplays.h"
#include <defines.h>

#include <cstdlib>
#include <algorithm>
#include <cmath>
#include "ship/utils/StringHelper.h"
#include "GameExtractor.h"
#include "ExtraRacers.h"
#include "engine/mods/ModManager.h"
#include "ui/ImguiUI.h"
#include "ui/ControllerProfiles.h"
#include "ship/Context.h"
#include "ship/config/Config.h"
#include "ship/controller/controldevice/controller/mapping/ControllerDefaultMappings.h"
#include "resource/type/ResourceType.h"
#include "fast/resource/ResourceType.h"
#include "resource/importers/GenericArrayFactory.h"
#include "resource/importers/AudioBankFactory.h"
#include "resource/importers/AudioSampleFactory.h"
#include "resource/importers/AudioSequenceFactory.h"
#include "resource/importers/Vec3fFactory.h"
#include "resource/importers/Vec3sFactory.h"
#include "resource/importers/CPUFactory.h"
#include "resource/importers/CourseVtxFactory.h"
#include "resource/importers/TrackSectionsFactory.h"
#include "resource/importers/TrackPathPointFactory.h"
#include "resource/importers/ActorSpawnDataFactory.h"
#include "resource/importers/UnkActorSpawnDataFactory.h"
#include "resource/importers/ArrayFactory.h"
#include "resource/importers/MinimapFactory.h"
#include "resource/importers/BetterTextureFactory.h"
#include <ship/window/gui/Fonts.h>
#include "ship/window/gui/resource/Font.h"
#include "ship/window/gui/resource/FontFactory.h"
#include "libultraship/window/gui/InputEditorWindow.h"
#include "libultraship/window/gui/GfxDebuggerWindow.h"
#include "libultraship/controller/controldeck/ControlDeck.h"
#include "SpaghettiGui.h"

#include "port/interpolation/FrameInterpolation.h"
#include <fast/Fast3dWindow.h>
#include <fast/interpreter.h>
// #include <Fast3D/gfx_rendering_api.h>
#include <SDL2/SDL.h>

#include <utility>

#ifdef __SWITCH__
#include <ship/port/switch/SwitchImpl.h>
#endif

extern "C" {
bool prevAltAssets = false;
float gInterpolationStep = 0.0f;
#include <macros.h>
#include <fast/resource/factory/DisplayListFactory.h>
#include <fast/resource/factory/TextureFactory.h>
#include <fast/resource/factory/MatrixFactory.h>
#include <ship/resource/factory/BlobFactory.h>
#include <fast/resource/factory/VertexFactory.h>
#include <fast/resource/factory/LightFactory.h>
// #include <PngFactory.h>
#include "audio/internal.h"
#include "audio/GameAudio.h"
}

Fast::Interpreter* GetInterpreter() {
    return static_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow())
        ->GetInterpreterWeak()
        .lock()
        .get();
}

GameEngine* GameEngine::Instance;

bool CreateDirectoryRecursive(std::string const& dirName, std::error_code& err) {
    err.clear();
    if (!std::filesystem::create_directories(dirName, err)) {
        if (std::filesystem::exists(dirName)) {
            // The folder already exists:
            err.clear();
            return true;
        }
        return false;
    }
    return true;
}

GameEngine::GameEngine() {
    // Initialize context properties early to recognize paths properly for non-portable builds
    this->context = Ship::Context::CreateUninitializedInstance("Spaghetti Kart", "spaghettify", "spaghettify.cfg.json");

#ifdef __SWITCH__
    Ship::Switch::Init(Ship::PreInitPhase);
#endif

#ifdef _WIN32
    AllocConsole();
#endif

    this->context->InitConfiguration();    // without this line InitConsoleVariables fails at Config::Reload()
    // New profiles start in fullscreen; keep explicitly saved window preferences.
    auto config = this->context->GetConfig();
    if (!config->Contains("Window.Fullscreen.Enabled")) {
        config->SetBool("Window.Fullscreen.Enabled", true);
    }
    this->context->InitConsoleVariables(); // without this line the controldeck constructor failes in
                                           // ShipDeviceIndexMappingManager::UpdateControllerNamesFromConfig()

    auto defaultMappings = std::make_shared<Ship::ControllerDefaultMappings>(
        // KeyboardKeyToButtonMappings
        std::unordered_map<CONTROLLERBUTTONS_T, std::unordered_set<Ship::KbScancode>>{
            { BTN_A, { Ship::KbScancode::LUS_KB_SHIFT} },
            { BTN_B, { Ship::KbScancode::LUS_KB_CONTROL} },
            { BTN_L, { Ship::KbScancode::LUS_KB_Q} },
            { BTN_R, { Ship::KbScancode::LUS_KB_SPACE} },
            { BTN_Z, { Ship::KbScancode::LUS_KB_Z} },
            { BTN_START, { Ship::KbScancode::LUS_KB_ENTER} },
            { BTN_CUP, { Ship::KbScancode::LUS_KB_T} },
            { BTN_CDOWN, { Ship::KbScancode::LUS_KB_G} },
            { BTN_CLEFT, { Ship::KbScancode::LUS_KB_F} },
            { BTN_CRIGHT, { Ship::KbScancode::LUS_KB_H} },
            { BTN_DUP, { Ship::KbScancode::LUS_KB_NUMPAD8} },
            { BTN_DDOWN, { Ship::KbScancode::LUS_KB_NUMPAD2} },
            { BTN_DLEFT, { Ship::KbScancode::LUS_KB_NUMPAD4} },
            { BTN_DRIGHT, { Ship::KbScancode::LUS_KB_NUMPAD6} }
        },
        // KeyboardKeyToAxisDirectionMappings - use built-in LUS defaults
        std::unordered_map<Ship::StickIndex, std::vector<std::pair<Ship::Direction, Ship::KbScancode>>>{
            { Ship::StickIndex::LEFT_STICK, {
                { Ship::Direction::UP, Ship::KbScancode::LUS_KB_ARROWKEY_UP},
                { Ship::Direction::DOWN, Ship::KbScancode::LUS_KB_ARROWKEY_DOWN},
                { Ship::Direction::LEFT, Ship::KbScancode::LUS_KB_ARROWKEY_LEFT},
                { Ship::Direction::RIGHT, Ship::KbScancode::LUS_KB_ARROWKEY_RIGHT}
            }}
        },
        // SDLButtonToButtonMappings
        std::unordered_map<CONTROLLERBUTTONS_T, std::unordered_set<SDL_GameControllerButton>>{
            { BTN_A, { SDL_CONTROLLER_BUTTON_A } },
            { BTN_B, { SDL_CONTROLLER_BUTTON_X } },
            { BTN_START, { SDL_CONTROLLER_BUTTON_START } },
            { BTN_CLEFT, { SDL_CONTROLLER_BUTTON_Y } },
            { BTN_CDOWN, { SDL_CONTROLLER_BUTTON_B } },
            { BTN_DUP, { SDL_CONTROLLER_BUTTON_DPAD_UP } },
            { BTN_DDOWN, { SDL_CONTROLLER_BUTTON_DPAD_DOWN } },
            { BTN_DLEFT, { SDL_CONTROLLER_BUTTON_DPAD_LEFT } },
            { BTN_DRIGHT, { SDL_CONTROLLER_BUTTON_DPAD_RIGHT } },
            { BTN_R, { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER } },
            { BTN_L, { SDL_CONTROLLER_BUTTON_LEFTSHOULDER } }
        },
        // SDLButtonToAxisDirectionMappings - use built-in LUS defaults
        std::unordered_map<Ship::StickIndex, std::vector<std::pair<Ship::Direction, SDL_GameControllerButton>>>(),
        // SDLAxisDirectionToButtonMappings
        std::unordered_map<CONTROLLERBUTTONS_T, std::vector<std::pair<SDL_GameControllerAxis, int32_t>>>{
            { BTN_R, { { SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 1 } } },
            { BTN_Z, { { SDL_CONTROLLER_AXIS_TRIGGERLEFT, 1 } } },
            { BTN_CUP, { { SDL_CONTROLLER_AXIS_RIGHTY, -1 } } },
            { BTN_CRIGHT, { { SDL_CONTROLLER_AXIS_RIGHTX, 1 } } }
        },
        // SDLAxisDirectionToAxisDirectionMappings - use built-in LUS defaults
        std::unordered_map<Ship::StickIndex, std::vector<std::pair<Ship::Direction, std::pair<SDL_GameControllerAxis, int32_t>>>>()
    );

    auto buttonNames = std::unordered_map<CONTROLLERBUTTONS_T, std::string>({
                      { BTN_A, "A" },
                      { BTN_B, "B" },
                      { BTN_L, "L" },
                      { BTN_R, "R" },
                      { BTN_Z, "Z" },
                      { BTN_START, "Start" },
                      { BTN_CLEFT, "CLeft" },
                      { BTN_CRIGHT, "CRight" },
                      { BTN_CUP, "CUp" },
                      { BTN_CDOWN, "CDown" },
                      { BTN_DLEFT, "DLeft" },
                      { BTN_DRIGHT, "DRight" },
                      { BTN_DUP, "DUp" },
                      { BTN_DDOWN, "DDown" },
                  });
    auto controlDeck = std::make_shared<LUS::ControlDeck>(std::vector<CONTROLLERBUTTONS_T>(), defaultMappings, buttonNames);
    const std::string assets_path = Ship::Context::LocateFileAcrossAppDirs(engine_asset_file);
    this->context->InitResourceManager({assets_path}, {}, 3); // without this line InitWindow fails in Gui::Init()
    this->context->InitConsole(); // without this line the GuiWindow constructor fails in ConsoleWindow::InitElement()

    auto gui = std::make_shared<Ship::SpaghettiGui>(std::vector<std::shared_ptr<Ship::GuiWindow>>({}));
    auto wnd = std::make_shared<Fast::Fast3dWindow>(gui);

    // auto wnd = std::make_shared<Fast::Fast3dWindow>(std::vector<std::shared_ptr<Ship::GuiWindow>>({}));
    // auto wnd = std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());

    auto inputEditor = std::make_shared<LUS::InputEditorWindow>(CVAR_CONTROLLER_CONFIGURATION_WINDOW_OPEN, "Input Editor");
    inputEditor->SetPortProfilesDrawCallback(ControllerProfiles::DrawForPort);
    gui->AddGuiWindow(inputEditor);
    gui->AddGuiWindow(std::make_shared<LUS::GfxDebuggerWindow>(CVAR_GFX_DEBUGGER_WINDOW_OPEN, "GfxDebuggerWindow", ImVec2(520, 600)));

    this->context->Init({assets_path}, {}, 3, { 26800, 512, 1100 }, wnd, controlDeck);

#ifndef __SWITCH__
    Ship::Context::GetRawInstance()->GetLogger()->set_level(
        (spdlog::level::level_enum) CVarGetInteger("gDeveloperTools.LogLevel", 1));
    Ship::Context::GetRawInstance()->GetLogger()->set_pattern("[%H:%M:%S.%e] [%s:%#] [%l] %v");
#endif

    SPDLOG_INFO("Spaghetti Kart " SPAGHETTI_VERSION);
    SPDLOG_INFO(CVarGetInteger("gEnableDebugMode", 0) == 0 ? "Debug Mode deactivated" : "Debug Mode activated");

    wnd->SetRendererUCode(ucode_f3dex);
    //this->context->InitGfxDebugger();

    auto loader = context->GetResourceManager()->GetResourceLoader();
    loader->RegisterResourceFactory(std::make_shared<SM64::AudioBankFactoryV0>(), RESOURCE_FORMAT_BINARY, "AudioBank",
                                    static_cast<uint32_t>(SF64::ResourceType::Bank), 0);
    loader->RegisterResourceFactory(std::make_shared<SM64::AudioSampleFactoryV0>(), RESOURCE_FORMAT_BINARY,
                                    "AudioSample", static_cast<uint32_t>(SF64::ResourceType::Sample), 0);
    loader->RegisterResourceFactory(std::make_shared<SM64::AudioSequenceFactoryV0>(), RESOURCE_FORMAT_BINARY,
                                    "AudioSequence", static_cast<uint32_t>(SF64::ResourceType::Sequence), 0);
    loader->RegisterResourceFactory(std::make_shared<SF64::ResourceFactoryBinaryVec3fV0>(), RESOURCE_FORMAT_BINARY,
                                    "Vec3f", static_cast<uint32_t>(SF64::ResourceType::Vec3f), 0);
    loader->RegisterResourceFactory(std::make_shared<SF64::ResourceFactoryBinaryVec3sV0>(), RESOURCE_FORMAT_BINARY,
                                    "Vec3s", static_cast<uint32_t>(SF64::ResourceType::Vec3s), 0);
    loader->RegisterResourceFactory(std::make_shared<SF64::ResourceFactoryBinaryGenericArrayV0>(),
                                    RESOURCE_FORMAT_BINARY, "GenericArray",
                                    static_cast<uint32_t>(SF64::ResourceType::GenericArray), 0);
    // loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryTextureV0>(), RESOURCE_FORMAT_BINARY,
    //                                 "Texture", static_cast<uint32_t>(Fast::ResourceType::Texture), 0);
    // loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryTextureV1>(), RESOURCE_FORMAT_BINARY,
    //                                 "Texture", static_cast<uint32_t>(Fast::ResourceType::Texture), 1);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryTextureV0>(), RESOURCE_FORMAT_BINARY,
                                    "Texture", static_cast<uint32_t>(Fast::ResourceType::Texture), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryTextureV1>(), RESOURCE_FORMAT_BINARY,
                                    "Texture", static_cast<uint32_t>(Fast::ResourceType::Texture), 1);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryVertexV0>(), RESOURCE_FORMAT_BINARY,
                                    "Vertex", static_cast<uint32_t>(Fast::ResourceType::Vertex), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryXMLVertexV0>(), RESOURCE_FORMAT_XML, "Vertex",
                                    static_cast<uint32_t>(Fast::ResourceType::Vertex), 0);

    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryDisplayListV0>(),
                                    RESOURCE_FORMAT_BINARY, "DisplayList",
                                    static_cast<uint32_t>(Fast::ResourceType::DisplayList), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryXMLDisplayListV0>(), RESOURCE_FORMAT_XML,
                                    "DisplayList", static_cast<uint32_t>(Fast::ResourceType::DisplayList), 0);

    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryMatrixV0>(), RESOURCE_FORMAT_BINARY,
                                    "Matrix", static_cast<uint32_t>(Fast::ResourceType::Matrix), 0);
    loader->RegisterResourceFactory(std::make_shared<Ship::ResourceFactoryBinaryBlobV0>(), RESOURCE_FORMAT_BINARY,
                                    "Blob", static_cast<uint32_t>(Ship::ResourceType::Blob), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryLightV0>(), RESOURCE_FORMAT_BINARY,
                                    "Lights1", static_cast<uint32_t>(Fast::ResourceType::Light), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryArrayV0>(), RESOURCE_FORMAT_BINARY,
                                    "Array", static_cast<uint32_t>(MK64::ResourceType::MK_Array), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryCPUV0>(), RESOURCE_FORMAT_BINARY, "CPU",
                                    static_cast<uint32_t>(MK64::ResourceType::CPU), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryCourseVtxV0>(), RESOURCE_FORMAT_BINARY,
                                    "CourseVtx", static_cast<uint32_t>(MK64::ResourceType::CourseVertex), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryTrackSectionsV0>(),
                                    RESOURCE_FORMAT_BINARY, "TrackSections",
                                    static_cast<uint32_t>(MK64::ResourceType::TrackSection), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryXMLTrackSectionsV0>(),
                                    RESOURCE_FORMAT_XML, "TrackSections",
                                    static_cast<uint32_t>(MK64::ResourceType::TrackSection), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryTrackPathPointsV0>(),
                                    RESOURCE_FORMAT_BINARY, "Paths",
                                    static_cast<uint32_t>(MK64::ResourceType::Paths), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryXMLTrackPathPointsV0>(),
                                    RESOURCE_FORMAT_XML, "Paths",
                                    static_cast<uint32_t>(MK64::ResourceType::Paths), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryActorSpawnDataV0>(),
                                    RESOURCE_FORMAT_BINARY, "SpawnData",
                                    static_cast<uint32_t>(MK64::ResourceType::SpawnData), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryUnkActorSpawnDataV0>(),
                                    RESOURCE_FORMAT_BINARY, "UnkSpawnData",
                                    static_cast<uint32_t>(MK64::ResourceType::UnkSpawnData), 0);
    loader->RegisterResourceFactory(std::make_shared<MK64::ResourceFactoryBinaryMinimapV0>(), RESOURCE_FORMAT_BINARY,
                                    "Minimap", static_cast<uint32_t>(MK64::ResourceType::Minimap), 0);

    fontMono = CreateFontWithSize(16.0f, "fonts/Inconsolata-Regular.ttf");
    fontMonoLarger = CreateFontWithSize(20.0f, "fonts/Inconsolata-Regular.ttf");
    fontMonoLargest = CreateFontWithSize(24.0f, "fonts/Inconsolata-Regular.ttf");
    fontStandard = CreateFontWithSize(16.0f, "fonts/Montserrat-Regular.ttf");
    fontStandardLarger = CreateFontWithSize(20.0f, "fonts/Montserrat-Regular.ttf");
    fontStandardLargest = CreateFontWithSize(24.0f, "fonts/Montserrat-Regular.ttf");
    ImGui::GetIO().FontDefault = fontMono;
}

bool GameEngine::GenAssetFile() {
    auto extractor = new GameExtractor();

    if (!extractor->SelectGameFromUI()) {
        ShowMessage("Error", "No ROM selected.\n\nExiting...");
        // _Exit, not exit: this runs before the game world is initialized, so running the
        // global World destructor (CleanWorld) would dereference still-null singletons and crash.
        _Exit(1);
    }

    auto game = extractor->ValidateChecksum();
    if (!game.has_value()) {
        ShowMessage("Unsupported ROM",
                    "The provided ROM is not supported.\n\nCheck the readme for a list of supported versions.");
        _Exit(1);
    }

    ShowMessage(("Found " + game.value()).c_str(),
                "The extraction process will now begin.\n\nThis may take a few minutes.", SDL_MESSAGEBOX_INFORMATION);

    return extractor->GenerateOTR();
}

uint32_t GameEngine::GetInterpolationFPS() {
    if (Ship::Context::GetRawInstance()->GetWindow()->IsFastForward()) return 30;
    if (CVarGetInteger("gMatchRefreshRate", 0)) {
        return Ship::Context::GetRawInstance()->GetWindow()->GetCurrentRefreshRate();

    } else if (CVarGetInteger("gVsyncEnabled", 1) ||
               !Ship::Context::GetRawInstance()->GetWindow()->CanDisableVerticalSync()) {
        return std::min<uint32_t>(Ship::Context::GetRawInstance()->GetWindow()->GetCurrentRefreshRate(),
                                  CVarGetInteger("gInterpolationFPS", 30));
    }

    return CVarGetInteger("gInterpolationFPS", 30);
}

uint32_t GameEngine::GetInterpolationFrameCount() {
    return ceil((float) GetInterpolationFPS() / (60.0f / 2 /*gVIsPerFrame*/));
}

extern "C" uint32_t GameEngine_GetInterpolationFrameCount() {
    return GameEngine::GetInterpolationFrameCount();
}

void GameEngine::ShowMessage(const char* title, const char* message, SDL_MessageBoxFlags type) {
#if defined(__SWITCH__)
    SPDLOG_ERROR(message);
#else
    SDL_ShowSimpleMessageBox(type, title, message, nullptr);
    SPDLOG_ERROR(message);
#endif
}

int GameEngine::ShowYesNoBox(const char* title, const char* box) {
    int ret;
#ifdef _WIN32
    ret = MessageBoxA(nullptr, box, title, MB_YESNO | MB_ICONQUESTION);
#elif defined(__SWITCH__)
    SPDLOG_ERROR(box);
    return IDYES;
#else
    SDL_MessageBoxData boxData = { 0 };
    SDL_MessageBoxButtonData buttons[2] = { { 0 } };

    buttons[0].buttonid = IDYES;
    buttons[0].text = "Yes";
    buttons[0].flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
    buttons[1].buttonid = IDNO;
    buttons[1].text = "No";
    buttons[1].flags = SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
    boxData.numbuttons = 2;
    boxData.flags = SDL_MESSAGEBOX_INFORMATION;
    boxData.message = box;
    boxData.title = title;
    boxData.buttons = buttons;
    SDL_ShowMessageBox(&boxData, &ret);
#endif
    return ret;
}

void GameEngine::Create() {
    const auto instance = Instance = new GameEngine();
    InitModsSystem();
    ExtraRacers::Load();
    instance->gHMAS = new HMAS();
    KameAudio_Init();
    instance->AudioInit();
    GameUI::SetupGuiElements();
#if defined(__SWITCH__) || defined(__WIIU__)
    CVarRegisterInteger("gControlNav", 1); // always enable controller nav on switch/wii u
#endif
}

void GameEngine::Destroy() {
    MultiplayerDisplays_Stop();
    AudioExit();
#ifdef __SWITCH__
    Ship::Switch::Exit();
#endif
    UnloadMods();
    GameUI::Destroy();
    delete GameEngine::Instance;
    GameEngine::Instance = nullptr;
}

bool ShouldClearTextureCacheAtEndOfFrame = false;

void GameEngine::StartFrame() const {
    auto window = this->context->GetWindow();
    const auto& io = ImGui::GetIO();
    window->SetFastForward(CVarGetInteger("gTabFastForward", 1) &&
        !io.AppFocusLost && !io.WantCaptureKeyboard && !io.WantTextInput &&
        ImGui::IsKeyDown(ImGuiKey_Tab) && !io.KeyAlt && !io.KeyCtrl && !io.KeySuper);
    using Ship::KbScancode;
    const int32_t dwScancode = this->context->GetWindow()->GetLastScancode();
    this->context->GetWindow()->SetLastScancode(-1);

    switch (dwScancode) {
        case KbScancode::LUS_KB_TAB: {
            if (CVarGetInteger("gTabFastForward", 1) ||
                !CVarGetInteger("gEnhancements.Mods.AlternateAssetsHotkey", 1)) break;
            // Toggle HD Assets
            CVarSetInteger("gEnhancements.Mods.AlternateAssets", !CVarGetInteger("gEnhancements.Mods.AlternateAssets", 0));
            break;
        }
        case KbScancode::LUS_KB_P: {

            break;
        }
        default:
            break;
    }
}

// void GameEngine::ProcessFrame(void (*run_one_game_iter)()) const {
//     //this->context->GetWindow()->MainLoop(run_one_game_iter);
//     Instance->context->GetWindow()->MainLoop(run_one_game_iter);
// }

void GameEngine::RunCommands(Gfx* pool, const std::vector<std::unordered_map<Mtx*, MtxF>>& mtx_replacements) {
    auto wnd = std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());

    if (wnd == nullptr) {
        return;
    }

    auto interpreter = wnd->GetInterpreterWeak().lock().get();

    // Process window events for resize, mouse, keyboard events
    wnd->HandleEvents();

    interpreter->mInterpolationIndex = 0;

    for (const auto& mtxStack : mtx_replacements) {
        wnd->DrawAndRunGraphicsCommands(pool, mtxStack);
        interpreter->mInterpolationIndex++;
    }

    bool curAltAssets = CVarGetInteger("gEnhancements.Mods.AlternateAssets", 0);
    if (prevAltAssets != curAltAssets) {
        prevAltAssets = curAltAssets;
        Ship::Context::GetRawInstance()->GetResourceManager()->SetAltAssetsEnabled(curAltAssets);
        gfx_texture_cache_clear();
    }
}

/**
 * During the draw phase, the gfx pool is filled with graphics commands.
 * At the end of the game loop, these commands are sent into lus and interpreted
 * or translated into modern graphics commands
 */
void GameEngine::ProcessGfxCommands(Gfx* pool) {
    MultiplayerDisplays_Update();
    std::vector<std::unordered_map<Mtx*, MtxF>> mtx_replacements;
    int target_fps = GameEngine::Instance->GetInterpolationFPS();
    if (CVarGetInteger("gModifyInterpolationTargetFPS", 0)) {
        target_fps = CVarGetInteger("gInterpolationTargetFPS", 60);
    }
    static int last_fps;
    static int last_update_rate;
    static int time;
    if (Ship::Context::GetRawInstance()->GetWindow()->IsFastForward()) {
        // One rendered frame per game iteration, with presentation waits off.
        // Increasing interpolation FPS alone would leave simulation at 30 Hz.
        auto wnd = std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());
        if (wnd) wnd->SetTargetFps(30);
        RunCommands(pool, std::vector<std::unordered_map<Mtx*, MtxF>>(1));
        time = 0;
        last_fps = 0;
        return;
    }
    int fps = target_fps;
    int original_fps = 60 / 2 /*gVIsPerFrame*/;

    if (target_fps == 30 || original_fps > target_fps) {
        fps = original_fps;
    }

    if (last_fps != fps || last_update_rate != 2 /*gVIsPerFrame*/) {
        time = 0;
    }

    // time_base = fps * original_fps (one second)
    int next_original_frame = fps;

    // Get matrix replacements for intermediate frames
    while (time + original_fps <= next_original_frame) {
        time += original_fps;
        if (time != next_original_frame) {
            mtx_replacements.push_back(FrameInterpolation_Interpolate((float) time / next_original_frame));
        } else {
            mtx_replacements.emplace_back(); // No interpolation for key frames
        }
    }
    // printf("mtxf size: %d\n", mtx_replacements.size());

    time -= fps;

    auto wnd = std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());
    if (wnd != nullptr) {
        wnd->SetTargetFps(GetInterpolationFPS());
        wnd->SetMaximumFrameLatency(1);
    }
    RunCommands(pool, mtx_replacements);

    last_fps = fps;
    last_update_rate = 2;
}

// Audio
void GameEngine::HandleAudioThread() {
    while (audio.running) {
        {
            std::unique_lock<std::mutex> Lock(audio.mutex);
            while (!audio.processing && audio.running) {
                audio.cv_to_thread.wait(Lock);
            }

            if (!audio.running) {
                break;
            }
        }
        std::unique_lock<std::mutex> Lock(audio.mutex);

        int samples_left = AudioPlayerBuffered();
        u32 num_audio_samples = samples_left < AudioPlayerGetDesiredBuffered() ? SAMPLES_HIGH : SAMPLES_LOW;

        s16 nas_buffer[SAMPLES_PER_FRAME] = { 0 };
        f32 hmas_buffer[SAMPLES_PER_FRAME] = { 0 };
        s16 mix_buffer[SAMPLES_PER_FRAME] = { 0 };

        for (size_t i = 0; i < NUM_AUDIO_CHANNELS; i++) {
            create_next_audio_buffer(nas_buffer + i * (num_audio_samples * 2), num_audio_samples);
        }

        const size_t sampleCount = static_cast<size_t>(num_audio_samples) * NUM_AUDIO_CHANNELS * 2;
        GameEngine::Instance->gHMAS->CreateBuffer((u8*)hmas_buffer, sampleCount * sizeof(float));

        const float configuredVolume = CVarGetFloat("gGameMasterVolume", 1.0f);
        const float master_vol = std::isfinite(configuredVolume) ? std::clamp(configuredVolume, 0.0f, 1.0f) : 1.0f;

        // Mix in float and clamp BEFORE converting to signed PCM16. An
        // overflowing integer sum previously wrapped around, causing sharp crackles.
        for (size_t i = 0; i < sampleCount; i++) {
            const float custom = std::isfinite(hmas_buffer[i]) ? hmas_buffer[i] : 0.0f;
            const float mixed = static_cast<float>(nas_buffer[i]) + custom * master_vol * 32767.0f;
            mix_buffer[i] = static_cast<s16>(std::clamp(mixed, -32768.0f, 32767.0f));
        }

        // Advance audio state with the game, but never queue unbounded audio
        // while the simulation runs faster than the physical audio device.
        if (!Ship::Context::GetRawInstance()->GetWindow()->IsFastForward())
            AudioPlayerPlayFrame((u8*) mix_buffer, 2 * num_audio_samples * 4);

        audio.processing = false;
        audio.cv_from_thread.notify_one();
    }
}

void GameEngine::StartAudioFrame() {
    {
        std::unique_lock<std::mutex> Lock(audio.mutex);
        audio.processing = true;
    }

    audio.cv_to_thread.notify_one();
}

void GameEngine::EndAudioFrame() {
    {
        std::unique_lock<std::mutex> Lock(audio.mutex);
        while (audio.processing) {
            audio.cv_from_thread.wait(Lock);
        }
    }
}

void GameEngine::AudioInit() {
    const auto resourceMgr = Ship::Context::GetRawInstance()->GetResourceManager();
    resourceMgr->LoadResources("sound");
    const auto banksFiles = resourceMgr->GetArchiveManager()->ListFiles("sound/banks/*");
    const auto sequences_files = resourceMgr->GetArchiveManager()->ListFiles("sound/sequences/*");

    Instance->sequenceTable.resize(512);
    Instance->audioSequenceTable.resize(512);
    Instance->banksTable.resize(512);

    for (auto& bank : *banksFiles) {
        auto path = "__OTR__" + bank;
        const auto ctl = static_cast<CtlEntry*>(ResourceGetDataByName(path.c_str()));
        this->bankMapTable[bank] = ctl->bankId;
        SPDLOG_INFO("Loaded bank: {}", bank);
    }

    for (auto& sequence : *sequences_files) {
        if (sequence.find('.') != std::string::npos) {
            continue;
        }
        auto path = "__OTR__" + sequence;
        auto seq = static_cast<AudioSequenceData*>(ResourceGetDataByName(path.c_str()));
        Instance->sequenceTable[seq->id] = path;
        SPDLOG_INFO("Loaded sequence: {}", sequence);
    }

    if (!audio.running) {
        audio.running = true;
        audio.thread = std::thread(HandleAudioThread);
        SPDLOG_INFO("Audio thread started");
    }
}

void GameEngine::AudioExit() {
    {
        std::unique_lock lock(audio.mutex);
        audio.running = false;
    }
    audio.cv_to_thread.notify_all();

    // Wait until the audio thread quit
    audio.thread.join();
}

uint8_t GameEngine::GetBankIdByName(const std::string& name) {
    if (Instance->bankMapTable.contains(name)) {
        return Instance->bankMapTable[name];
    }
    return 0;
}

ImFont* GameEngine::CreateFontWithSize(float size, std::string fontPath) {
    auto mImGuiIo = &ImGui::GetIO();
    ImFont* font;
    // Rasterize the glyph atlas at higher density so menu text stays sharp on HiDPI/Retina
    // displays. Bake at retinaScale * maxMenuScale so the runtime Menu Scale setting
    // (FontGlobalScale) only ever downsamples the atlas rather than stretching it blurry.
    float rasterDensity = 1.0f;
#if defined(__APPLE__)
    constexpr float kRetinaScale = 2.0f;  // Retina backing scale
    constexpr float kMaxMenuScale = 2.0f; // keep in sync with the gSettings.Menu.Scale slider Max
    rasterDensity = kRetinaScale * kMaxMenuScale;
#endif
    if (fontPath == "") {
        ImFontConfig fontCfg = ImFontConfig();
        fontCfg.OversampleH = fontCfg.OversampleV = 1;
        fontCfg.PixelSnapH = true;
        fontCfg.SizePixels = size;
        fontCfg.RasterizerDensity = rasterDensity;
        font = mImGuiIo->Fonts->AddFontDefault(&fontCfg);
    } else {
        auto initData = std::make_shared<Ship::ResourceInitData>();
        initData->Format = RESOURCE_FORMAT_BINARY;
        initData->Type = static_cast<uint32_t>(RESOURCE_TYPE_FONT);
        initData->ResourceVersion = 0;
        initData->Path = fontPath;
        std::shared_ptr<Ship::Font> fontData = std::static_pointer_cast<Ship::Font>(
            Ship::Context::GetRawInstance()->GetResourceManager()->LoadResource(fontPath, false, initData));
        char* fontDataPtr = (char*) malloc(fontData->DataSize);
        memcpy(fontDataPtr, fontData->Data, fontData->DataSize);
        ImFontConfig fontCfg = ImFontConfig();
        fontCfg.RasterizerDensity = rasterDensity;
        font = mImGuiIo->Fonts->AddFontFromMemoryTTF(fontDataPtr, fontData->DataSize, size, &fontCfg);
    }
    // FontAwesome fonts need to have their sizes reduced by 2.0f/3.0f in order to align correctly
    float iconFontSize = size * 2.0f / 3.0f;
    static const ImWchar sIconsRanges[] = { ICON_MIN_FA, ICON_MAX_16_FA, 0 };
    ImFontConfig iconsConfig;
    iconsConfig.MergeMode = true;
    iconsConfig.PixelSnapH = true;
    iconsConfig.GlyphMinAdvanceX = iconFontSize;
    iconsConfig.RasterizerDensity = rasterDensity;
    mImGuiIo->Fonts->AddFontFromMemoryCompressedBase85TTF(fontawesome_compressed_data_base85, iconFontSize,
                                                          &iconsConfig, sIconsRanges);
    return font;
}

// End

extern "C" uint32_t GameEngine_GetSampleRate() {
    auto player = Ship::Context::GetRawInstance()->GetAudio()->GetAudioPlayer();
    if (player == nullptr) {
        return 0;
    }

    if (!player->IsInitialized()) {
        return 0;
    }

    return player->GetSampleRate();
}

extern "C" uint32_t GameEngine_GetSamplesPerFrame() {
    return SAMPLES_PER_FRAME;
}

extern "C" CtlEntry* GameEngine_LoadBank(const uint8_t bankId) {
    const auto engine = GameEngine::Instance;

    if (bankId >= engine->bankMapTable.size()) {
        return nullptr;
    }

    if (engine->banksTable[bankId] != nullptr) {
        return engine->banksTable[bankId];
    }

    for (auto& bank : engine->bankMapTable) {
        if (bank.second == bankId) {
            const auto ctl = static_cast<CtlEntry*>(ResourceGetDataByName(("__OTR__" + bank.first).c_str()));
            engine->banksTable[bankId] = ctl;
            return ctl;
        }
    }
    return nullptr;
}

extern "C" uint8_t GameEngine_IsBankLoaded(const uint8_t bankId) {
    const auto engine = GameEngine::Instance;
    GameEngine_LoadBank(bankId);
    return engine->banksTable[bankId] != nullptr;
}

extern "C" void GameEngine_UnloadBank(const uint8_t bankId) {
    const auto engine = GameEngine::Instance;
    engine->banksTable[bankId] = nullptr;
}

extern "C" AudioSequenceData* GameEngine_LoadSequence(const uint8_t seqId) {
    auto engine = GameEngine::Instance;

    if (engine->sequenceTable[seqId].empty()) {
        return nullptr;
    }

    if (engine->audioSequenceTable[seqId] != nullptr) {
        return engine->audioSequenceTable[seqId];
    }

    auto sequences = static_cast<AudioSequenceData*>(ResourceGetDataByName(engine->sequenceTable[seqId].c_str()));
    engine->audioSequenceTable[seqId] = sequences;
    return sequences;
}

extern "C" uint32_t GameEngine_GetSequenceCount() {
    auto engine = GameEngine::Instance;
    return engine->sequenceTable.size();
}

extern "C" uint8_t GameEngine_IsSequenceLoaded(const uint8_t seqId) {
    return GameEngine_LoadSequence(seqId) != nullptr;
}

extern "C" void GameEngine_UnloadSequence(const uint8_t seqId) {
    const auto engine = GameEngine::Instance;
    engine->audioSequenceTable[seqId] = nullptr;
}

extern "C" float GameEngine_GetAspectRatio() {
    auto gfx_current_dimensions = GetInterpreter()->mCurDimensions;
    return gfx_current_dimensions.aspect_ratio;
}

extern "C" uint32_t GameEngine_GetGameVersion() {
    return 0x00000001;
}

static const char* const sOtrSignature = "__OTR__";

extern "C" bool GameEngine_OTRSigCheck(const char* data) {
    return strncmp(data, sOtrSignature, strlen(sOtrSignature)) == 0;
}

extern "C" int32_t GameEngine_ResourceGetTexTypeByName(const char* name) {
    const auto res = std::static_pointer_cast<Fast::Texture>(ResourceLoad(name));

    if (res != nullptr) {
        return (int16_t) res->Type;
    }

    SPDLOG_ERROR("Given texture path {} is a non-existent resource", name);
    return -1;
}

// struct TimedEntry {
//     uint64_t duration;
//     TimerAction action;
//     int32_t* address;
//     int32_t value;
//     bool active;
// };

// std::vector<TimedEntry> gTimerTasks;

// uint64_t Timer_GetCurrentMillis() {
//     return SDL_GetTicks();
// }

// extern "C" s32 Timer_CreateTask(u64 time, TimerAction action, s32* address, s32 value) {
//     const auto millis = Timer_GetCurrentMillis();
//     TimedEntry entry = {
//         .duration = millis + CYCLES_TO_MSEC_PC(time),
//         .action = action,
//         .address = address,
//         .value = value,
//         .active = true,
//     };

//     gTimerTasks.push_back(entry);

//     return gTimerTasks.size() - 1;
// }

extern "C" void Timer_Increment(int32_t* address, int32_t value) {
    *address += value;
}

extern "C" void Timer_SetValue(int32_t* address, int32_t value) {
    *address = value;
}

extern "C" float OTRGetAspectRatio() {
    return GetInterpreter()->mCurDimensions.aspect_ratio;
}

extern "C" float OTRGetDimensionFromLeftEdge(float v) {
    return (SCREEN_WIDTH / 2 - SCREEN_HEIGHT / 2 * OTRGetAspectRatio() + (v));
}

extern "C" int16_t OTRGetRectDimensionFromLeftEdge(float v) {
    return ((int) floorf(OTRGetDimensionFromLeftEdge(v)));
}

extern "C" float OTRGetDimensionFromRightEdge(float v) {
    return (SCREEN_WIDTH / 2 + SCREEN_HEIGHT / 2 * OTRGetAspectRatio() - (SCREEN_WIDTH - v));
}

extern "C" int16_t OTRGetRectDimensionFromRightEdge(float v) {
    return ((int) ceilf(OTRGetDimensionFromRightEdge(v)));
}

/**
 * Centers an item in a given area.
 *
 * Adds the number of extended screen pixels to the location to center.
 * This allows stretching the game window really wide, and the item will stay in-place.
 *
 * This is not for centering in the direct center of the screen.
 *
 * How to use:
 *
 * s32 center = OTRCalculateCenterOfAreaFromRightEdge((SCREEN_WIDTH / 4) + (SCREEN_WIDTH / 2));
 * x = center - (texWidth / 2)
 * x2 = center + (texWidth / 2)
 */
extern "C" uint32_t OTRCalculateCenterOfAreaFromRightEdge(int32_t center) {
    return ((OTRGetDimensionFromRightEdge(SCREEN_WIDTH) - SCREEN_WIDTH) / 2) + center;
}

extern "C" uint32_t OTRCalculateCenterOfAreaFromLeftEdge(int32_t center) {
    return ((OTRGetDimensionFromLeftEdge(0) - SCREEN_WIDTH) / 2) + center;
}

// Gets the width of the current render target area
extern "C" uint32_t OTRGetGameRenderWidth() {
    return GetInterpreter()->mCurDimensions.width;
}

// Gets the height of the current render target area
extern "C" uint32_t OTRGetGameRenderHeight() {
    return GetInterpreter()->mCurDimensions.height;
}

extern "C" uint32_t OTRGetGameViewportWidth() {
    return GetInterpreter()->mGameWindowViewport.width;
}

extern "C" uint32_t OTRGetGameViewportHeight() {
    return GetInterpreter()->mGameWindowViewport.height;
}

extern "C" const char* BonusBomb_BodyTexture(int frame);

// Compose HD item icons from the installed Reloaded pack. Nothing is written
// to the user's archives; the ordinary indexed artwork remains the fallback.
#include <assets/textures/common_data.h>
#include <fast/resource/type/Texture.h>
#include <ship/resource/ResourceManager.h>
#include <libultraship/bridge/resourcebridge.h>
#include <array>
#include <cstring>

namespace {
using HDTexture = std::shared_ptr<Fast::Texture>;
constexpr int HDItemIds[] = {ITEM_TRIPLE_GREEN_SHELL, ITEM_TRIPLE_RED_SHELL,
    ITEM_GREEN_SHELL_SCATTER, ITEM_GREEN_SHELL_BURST, ITEM_GIANT_BANANA, ITEM_GIANT_GREEN_SHELL, ITEM_BONUS_BOMB};
alignas(8) const char HDItemNames[][64] = {
    "__OTR__textures/runtime/item_five_green_hd",
    "__OTR__textures/runtime/item_five_red_hd",
    "__OTR__textures/runtime/item_scatter_hd",
    "__OTR__textures/runtime/item_burst_hd",
    "__OTR__textures/runtime/item_giant_banana_hd",
    "__OTR__textures/runtime/item_giant_green_hd",
    "__OTR__textures/runtime/item_bomb_hd"
};
constexpr int HDItemCount = sizeof(HDItemIds)/sizeof(HDItemIds[0]);
std::array<HDTexture, HDItemCount> hdItemTextures;
bool hdItemsPrepared = false;

HDTexture loadHDItem(const char* name, int minWidth=80, int minHeight=64) {
    auto t = std::dynamic_pointer_cast<Fast::Texture>(ResourceLoad(name));
    if (!t || !t->ImageData || t->Type != Fast::TextureType::RGBA32bpp ||
        !(t->Flags & TEX_FLAG_LOAD_AS_IMG) || t->Width < minWidth || t->Height < minHeight ||
        t->Width > 2048 || t->Height > 2048 ||
        t->ImageDataSize < size_t(t->Width)*t->Height*4) return nullptr;
    return t;
}
struct HDArt {
    HDTexture texture;
    int x=0, y=0, w=0, h=0;
    std::vector<uint8_t> mask;
};
HDArt cropHDItem(HDTexture source, const HDTexture& blank) {
    HDArt a;
    if (!source || !blank) return a;
    a.texture = source;
    const int w=source->Width, h=source->Height;
    a.mask.resize(size_t(w)*h);
    int left=w, top=h, right=-1, bottom=-1;
    for (int y=3*h/32; y<29*h/32; ++y) for (int x=3*w/40; x<37*w/40; ++x) {
        const auto* p=source->ImageData+4*(size_t(y)*w+x);
        const auto* b=blank->ImageData+4*(size_t(y*blank->Height/h)*blank->Width+x*blank->Width/w);
        const int difference=std::abs(int(p[0])-b[0])+std::abs(int(p[1])-b[1])+
            std::abs(int(p[2])-b[2])+std::abs(int(p[3])-b[3]);
        if (p[3]<16 || difference<32) continue;
        a.mask[size_t(y)*w+x]=1;
        left=std::min(left,x); top=std::min(top,y); right=std::max(right,x); bottom=std::max(bottom,y);
    }
    if (right>=left && bottom>=top) { a.x=left; a.y=top; a.w=right-left+1; a.h=bottom-top+1; }
    return a;
}
HDArt cropHDSprite(HDTexture source) {
    HDArt a;
    if (!source) return a;
    a.texture=source;
    const int w=source->Width,h=source->Height;
    a.mask.resize(size_t(w)*h);
    int left=w,top=h,right=-1,bottom=-1;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        const size_t i=size_t(y)*w+x;
        if(source->ImageData[4*i+3]<16) continue;
        a.mask[i]=1;
        left=std::min(left,x);top=std::min(top,y);
        right=std::max(right,x);bottom=std::max(bottom,y);
    }
    if(right>=left && bottom>=top) {a.x=left;a.y=top;a.w=right-left+1;a.h=bottom-top+1;}
    return a;
}
struct HDCanvas {
    HDTexture t;
    void pixel(int x,int y,const uint8_t* color) {
        if(x<3*t->Width/40 || x>=37*t->Width/40 || y<3*t->Height/32 || y>=29*t->Height/32) return;
        auto* p=t->ImageData+4*(size_t(y)*t->Width+x);
        const unsigned alpha=color[3], inv=255-alpha;
        const unsigned out=alpha+(p[3]*inv+127)/255;
        if(!out) return;
        for(int c=0;c<3;++c) p[c]=uint8_t((color[c]*alpha+(p[c]*p[3]*inv+127)/255+out/2)/out);
        p[3]=uint8_t(out);
    }
    void rect(int x,int y,int w,int h,uint32_t rgba) {
        const uint8_t c[]={uint8_t(rgba>>24),uint8_t(rgba>>16),uint8_t(rgba>>8),uint8_t(rgba)};
        for(int py=y*t->Height/32;py<(y+h)*t->Height/32;++py)
            for(int px=x*t->Width/40;px<(x+w)*t->Width/40;++px) pixel(px,py,c);
    }
    void stamp(const HDArt& a,int x,int y,int w,int h) {
        if(!a.w || !a.h) return;
        const int boxW=w*t->Width/40,boxH=h*t->Height/32;
        // Preserve the artwork aspect ratio instead of stretching it.
        const float scale=std::min(float(boxW)/a.w,float(boxH)/a.h);
        const int dw=std::max(1,int(a.w*scale)),dh=std::max(1,int(a.h*scale));
        const int ox=x*t->Width/40+(boxW-dw)/2,oy=y*t->Height/32+(boxH-dh)/2;
        for(int j=0;j<dh;++j) for(int i=0;i<dw;++i) {
            const size_t index=size_t(a.y+j*a.h/dh)*a.texture->Width+a.x+i*a.w/dw;
            if(a.mask[index]) pixel(ox+i,oy+j,a.texture->ImageData+4*index);
        }
    }
    // Smooth fallback Bob-omb if the pack does not replace the ceremony sprite.
    // Draw directly into the HD canvas, not into a 40x32 indexed texture.
    void ellipse(float cx,float cy,float rx,float ry,uint32_t rgba) {
        const float sx=t->Width/40.0f,sy=t->Height/32.0f;
        for(int y=int((cy-ry)*sy);y<=int((cy+ry)*sy);++y)
            for(int x=int((cx-rx)*sx);x<=int((cx+rx)*sx);++x) {
                int hits=0;
                for(int j=0;j<2;++j) for(int i=0;i<2;++i) {
                    const float dx=((x+(i+.5f)*.5f)/sx-cx)/rx;
                    const float dy=((y+(j+.5f)*.5f)/sy-cy)/ry;
                    if(dx*dx+dy*dy<=1.0f) ++hits;
                }
                if(hits) {
                    const uint8_t c[]={uint8_t(rgba>>24),uint8_t(rgba>>16),uint8_t(rgba>>8),
                        uint8_t((rgba&255)*hits/4)};
                    pixel(x,y,c);
                }
            }
    }
    void bomb() {
        ellipse(20,17,11,11,0x151A28FF);
        ellipse(19,15,9,9,0x263348FF);
        ellipse(15,11,3.8f,2.4f,0x60768CA0);
        ellipse(14.5f,20,1.8f,2.0f,0x647182FF);
        ellipse(14.5f,19.5f,1.3f,1.5f,0x080B12FF);
        ellipse(25.5f,20,1.8f,2.0f,0x647182FF);
        ellipse(25.5f,19.5f,1.3f,1.5f,0x080B12FF);
        rect(15,6,10,3,0xC3CBD4FF);
        rect(19,4,2,3,0xB18B43FF);
    }
    void arrow(int x,int y,int dx,int dy) {
        for(int k=0;k<4;++k) rect(x+k*dx,y+k*dy,1,1,0xFFFFFFFF);
        for(int j=-2;j<=2;++j) rect(x+2*dx-j*dy,y+2*dy+j*dx,1,1,0xFFFFFFFF);
        rect(x+4*dx,y+4*dy,1,1,0xFFFFFFFF);
    }
    void ten() {
        rect(28,22,9,7,0x000000FF);rect(29,23,1,5,0xFFFFFFFF);
        rect(32,23,4,1,0xFFFFFFFF);rect(32,27,4,1,0xFFFFFFFF);
        rect(32,23,1,5,0xFFFFFFFF);rect(35,23,1,5,0xFFFFFFFF);
    }
    void special() {
        constexpr uint8_t glyphs[7][7]={{7,8,8,6,1,1,14},{14,9,9,14,8,8,8},
            {15,8,8,14,8,8,15},{7,8,8,8,8,8,7},{3,3,3,3,3,3,3},
            {6,9,9,15,9,9,9},{8,8,8,8,8,8,15}};
        for(int pass=0;pass<2;++pass) {
            int x=4;
            for(int g=0;g<7;++g) {
                int width=g==4?2:4;
                for(int y=0;y<7;++y) for(int j=0;j<width;++j)
                    if(glyphs[g][y]&(1<<(width-1-j))) {
                        if(!pass) rect(x+j-1,18+y,3,3,0x392012FF);
                        else rect(x+j,19+y,1,1,y<2?0xFFFFB0FF:y<5?0xFFD040FF:0xFFB520FF);
                    }
                x+=width+1;
            }
        }
    }
};
void prepareHDItems() {
    hdItemsPrepared=true;
    const auto blank=loadHDItem(common_texture_item_window_none);
    if(!blank) return;
    const HDArt green=cropHDItem(loadHDItem(common_texture_item_window_green_shell),blank);
    const HDArt red=cropHDItem(loadHDItem(common_texture_item_window_red_shell),blank);
    const HDArt banana=cropHDItem(loadHDItem(common_texture_item_window_banana),blank);
    const HDArt bomb=cropHDSprite(loadHDItem(BonusBomb_BodyTexture(0),64,64));
    for(int slot=0;slot<HDItemCount;++slot) {
        const auto& art=slot==1?red:slot==4?banana:slot==6?bomb:green;
        if(slot!=6 && (!art.w || !art.h)) continue;
        auto init=std::make_shared<Ship::ResourceInitData>();
        init->Path=HDItemNames[slot]+7;
        auto tex=std::make_shared<Fast::Texture>(init);
        tex->Width=blank->Width;tex->Height=blank->Height;
        tex->Type=Fast::TextureType::RGBA32bpp;tex->Flags=TEX_FLAG_LOAD_AS_IMG;
        tex->ImageDataSize=uint32_t(tex->Width)*tex->Height*4;
        tex->ImageData=new uint8_t[tex->ImageDataSize];
        std::memcpy(tex->ImageData,blank->ImageData,tex->ImageDataSize);
        HDCanvas c{tex};
        if(slot<2) {
            for(int j=0;j<3;++j)c.stamp(art,3+j*11,5,12,10);
            for(int j=0;j<2;++j)c.stamp(art,9+j*12,17,12,10);
        } else if(slot==2) {
            c.stamp(art,10,9,20,16); c.arrow(20,8,0,-1); c.arrow(20,24,0,1);
            c.arrow(10,16,-1,0);c.arrow(30,16,1,0);c.ten();
        } else if(slot==3) {
            c.stamp(art,4,10,23,17);
            c.rect(20,5,12,5,0x8C9198FF);c.rect(32,6,5,3,0xDDE0E3FF);
            c.rect(23,10,3,5,0x62676EFF);c.rect(18,6,2,3,0xFFFFFFFF);c.ten();
        } else if(slot==6) {
            if(art.w && art.h) c.stamp(art,7,3,26,26);
            else c.bomb();
            // Show a lit fuse in the HUD as well (the original spark is animated in-world).
            c.ellipse(20,4.5f,2.1f,1.4f,0xFF7C22FF);
            c.ellipse(20,4.3f,1.1f,.8f,0xFFFFB8FF);
        } else {
            c.stamp(art,3,3,34,26);c.special();
        }
        hdItemTextures[slot]=tex;
    }
}
}
extern "C" const char* ItemIcons_HDTexture(int item) {
    if(!CVarGetInteger(CVAR_MK64_RELOADED_HD,0)) return nullptr;
    int slot=0;
    while(slot<HDItemCount && HDItemIds[slot]!=item) ++slot;
    if(slot==HDItemCount) return nullptr;
    if(!hdItemsPrepared) prepareHDItems();
    const auto& tex=hdItemTextures[slot];
    if(!tex) return nullptr;
    auto rm=Ship::Context::GetRawInstance()->GetResourceManager();
    const char* path=HDItemNames[slot]+7;
    if(rm->GetCachedResource(path,true)!=tex) rm->CacheExternalResource(path,tex);
    return HDItemNames[slot];
}

// Native engine-class buttons use dedicated artwork, not the dialogue font.
// Construct 200cc from the installed 100cc and 50cc art at its actual
// resolution. Keep the original zeroes and cc; mirror the 5 to form a 2.
namespace {
struct ClassArtwork {
    int w=0,h=0;
    std::vector<uint8_t> pixels;
    const uint8_t* at(int x,int y) const { return &pixels[4*(size_t(y)*w+x)]; }
};
ClassArtwork readClassArtwork(const char* name) {
    ClassArtwork a;
    auto t=std::dynamic_pointer_cast<Fast::Texture>(ResourceLoad(name));
    if(!t || !t->ImageData || !t->Width || !t->Height || t->Width>2048 || t->Height>576) return a;
    const size_t count=size_t(t->Width)*t->Height;
    const bool rgba=t->Type==Fast::TextureType::RGBA32bpp;
    if(!rgba && t->Type!=Fast::TextureType::RGBA16bpp) return a;
    if(t->ImageDataSize<count*(rgba?4:2)) return a;
    a.w=t->Width;a.h=t->Height;a.pixels.resize(count*4);
    if(rgba) std::memcpy(a.pixels.data(),t->ImageData,count*4);
    else for(size_t i=0;i<count;++i) {
        const unsigned p=(unsigned(t->ImageData[2*i])<<8)|t->ImageData[2*i+1];
        a.pixels[4*i]=uint8_t(((p>>11)&31)*255/31);
        a.pixels[4*i+1]=uint8_t(((p>>6)&31)*255/31);
        a.pixels[4*i+2]=uint8_t(((p>>1)&31)*255/31);
        a.pixels[4*i+3]=(p&1)?255:0;
    }
    return a;
}
struct ClassBounds { int x0=0,x1=0,y0=0,y1=0; };
bool classBounds(const ClassArtwork& a,ClassBounds& b) {
    if(!a.w || !a.h) return false;
    b={a.w,-1,a.h,-1};
    for(int y=0;y<a.h;++y) for(int x=0;x<a.w;++x) if(a.at(x,y)[3]>32) {
        b.x0=std::min(b.x0,x);b.x1=std::max(b.x1,x);
        b.y0=std::min(b.y0,y);b.y1=std::max(b.y1,y);
    }
    return b.x1>=b.x0 && b.y1>=b.y0;
}
// Some replacement textures have an opaque flat background. Strip that
// background only when all four corners agree; retain original alpha otherwise.
void normalizeClassBackground(ClassArtwork& a) {
    if(!a.w || !a.h) return;
    const auto* c=a.at(0,0);
    const std::array<uint8_t,4> bg={c[0],c[1],c[2],c[3]};
    if(bg[3]<240) return;
    auto close=[&](const uint8_t* p) {
        return p[3]>=240 && std::abs(int(p[0])-bg[0])<=6 &&
            std::abs(int(p[1])-bg[1])<=6 && std::abs(int(p[2])-bg[2])<=6;
    };
    if(!close(a.at(a.w-1,0)) || !close(a.at(0,a.h-1)) || !close(a.at(a.w-1,a.h-1))) return;
    for(size_t i=0;i<a.pixels.size();i+=4)
        if(close(a.pixels.data()+i)) a.pixels[i+3]=0;
}
bool firstClassDigit(const ClassArtwork& a,const ClassBounds& b,float slope,int& left,int& right) {
    const int pad=a.h,mid=(b.y0+b.y1)/2;
    std::vector<int> cols(a.w+2*pad,0);
    for(int y=b.y0;y<=b.y1;++y) for(int x=b.x0;x<=b.x1;++x) if(a.at(x,y)[3]>32) {
        const int col=x-int(std::lround(slope*(y-mid)))+pad;
        if(col>=0 && col<int(cols.size())) ++cols[col];
    }
    int start=0;
    while(start<int(cols.size()) && !cols[start]) ++start;
    int end=start;
    while(end<int(cols.size()) && cols[end]) ++end;
    if(end-start<std::max(2,a.h/8) || end-start>a.w/2) return false;
    int next=end;
    while(next<int(cols.size()) && !cols[next]) ++next;
    if(next==int(cols.size())) return false;
    left=start-pad;right=end-pad-1;
    return true;
}
alignas(8) constexpr char class200Name[]="__OTR__textures/runtime/menu_200cc_v2";
std::shared_ptr<Fast::Texture> class200Art;

// Always produce a real menu texture, including if a replacement pack uses
// artwork that cannot be separated into individual digits. The fallback uses
// outlined italic pixel glyphs rather than the unrelated dialogue font.
ClassArtwork fallbackClass200(const ClassArtwork& reference) {
    ClassArtwork a;
    const int scale=std::clamp(reference.h/18,1,16);
    a.w=64*scale;a.h=18*scale;a.pixels.resize(size_t(a.w)*a.h*4);
    constexpr const char* glyphs[3][7]={
        {"01110","11011","00011","00110","01100","11000","11111"},
        {"01110","11011","11011","11011","11011","11011","01110"},
        {"00000","00000","01110","11011","11000","11011","01110"}
    };
    // Default to light lettering, or sample the predominant bright ink from
    // the native 100cc/HD reference so the fallback follows the active style.
    std::array<uint8_t,3> ink={255,255,255};
    unsigned best=0;
    for(size_t i=0;i<reference.pixels.size();i+=4) {
        const auto* p=reference.pixels.data()+i;
        const unsigned lum=unsigned(p[0])*3+unsigned(p[1])*6+p[2];
        if(p[3]>200 && lum>best) {best=lum;ink={p[0],p[1],p[2]};}
    }
    bool mask[18][64]={};
    for(int g=0;g<5;++g) {
        const int kind=g==0?0:g<3?1:2;
        for(int y=0;y<7;++y) for(int x=0;x<5;++x) if(glyphs[kind][y][x]=='1')
            for(int j=0;j<2;++j) for(int i=0;i<2;++i) {
                const int px=3+g*11+x*2+i+(6-y)/2,py=2+y*2+j;
                mask[py][px]=true;
            }
    }
    for(int y=0;y<18;++y) for(int x=0;x<64;++x) {
        bool edge=false;
        for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx)
            if(y+dy>=0 && y+dy<18 && x+dx>=0 && x+dx<64 && mask[y+dy][x+dx]) edge=true;
        if(!edge) continue;
        for(int dy=0;dy<scale;++dy) for(int dx=0;dx<scale;++dx) {
            auto* p=a.pixels.data()+4*(size_t(y*scale+dy)*a.w+x*scale+dx);
            if(mask[y][x]) {p[0]=ink[0];p[1]=ink[1];p[2]=ink[2];}
            p[3]=255;
        }
    }
    return a;
}
ClassArtwork composeClass200(ClassArtwork a,ClassArtwork b) {
    normalizeClassBackground(a);normalizeClassBackground(b);
    ClassBounds ba,bb;
    if(!classBounds(a,ba) || !classBounds(b,bb)) return fallbackClass200(a);
    int al=0,ar=0,bl=0,br=0;
    float slope=0;
    bool found=false;
    for(float test : {0.0f,-0.15f,-0.25f,0.15f,0.25f,-0.35f,0.35f,-0.50f,0.50f,-0.65f,0.65f}) {
        if(firstClassDigit(a,ba,test,al,ar) && firstClassDigit(b,bb,test,bl,br)) {
            slope=test;found=true;break;
        }
    }
    if(!found) return fallbackClass200(a);
    const int amid=(ba.y0+ba.y1)/2,bmid=(bb.y0+bb.y1)/2;
    const int oldWidth=ar-al+1;
    const int newWidth=std::max(1,int(std::lround((br-bl+1)*float(ba.y1-ba.y0+1)/(bb.y1-bb.y0+1))));
    const int delta=newWidth-oldWidth,shift=-delta/2;
    ClassArtwork out;
    out.w=a.w;out.h=a.h;out.pixels.resize(size_t(out.w)*out.h*4);
    auto put=[&](int x,int y,const uint8_t* p) {
        if(x>=0 && x<out.w && y>=0 && y<out.h && p[3])
            std::memcpy(out.pixels.data()+4*(size_t(y)*out.w+x),p,4);
    };
    // Preserve the native 00cc and reflect only the first digit of 50cc.
    for(int y=0;y<a.h;++y) for(int x=0;x<a.w;++x) {
        const int u=x-int(std::lround(slope*(y-amid)));
        if(u>ar) put(x+delta+shift,y,a.at(x,y));
    }
    for(int y=ba.y0;y<=ba.y1;++y) {
        const int sy=std::clamp(bb.y0+int((y-ba.y0)*float(bb.y1-bb.y0+1)/(ba.y1-ba.y0+1)),0,b.h-1);
        const int bs=int(std::lround(slope*(sy-bmid)));
        const int as=int(std::lround(slope*(y-amid)));
        for(int x=0;x<newWidth;++x) {
            const int sx=br-x*(br-bl+1)/newWidth+bs;
            if(sx>=0 && sx<b.w) put(al+x+as+shift,y,b.at(sx,sy));
        }
    }
    return out;
}
}
extern "C" const char* Menu200CC_GetTexture(const char* hundred,const char* fifty) {
    if(!class200Art) {
        const auto a=composeClass200(readClassArtwork(hundred),readClassArtwork(fifty));
        auto init=std::make_shared<Ship::ResourceInitData>();
        init->Path=class200Name+7;
        auto tex=std::make_shared<Fast::Texture>(init);
        tex->Width=a.w;tex->Height=a.h;tex->Type=Fast::TextureType::RGBA32bpp;
        tex->Flags=TEX_FLAG_LOAD_AS_IMG;tex->ImageDataSize=uint32_t(a.pixels.size());
        tex->ImageData=new uint8_t[tex->ImageDataSize];
        std::memcpy(tex->ImageData,a.pixels.data(),a.pixels.size());
        class200Art=tex;
    }
    auto rm=Ship::Context::GetRawInstance()->GetResourceManager();
    const char* path=class200Name+7;
    if(rm->GetCachedResource(path,true)!=class200Art) rm->CacheExternalResource(path,class200Art);
    return class200Name;
}

// Preserve all four native flashing body frames. Add the small recessed
// details in texture space so they remain attached to the billboard at
// every camera angle, with or without a replacement texture pack.
namespace {
alignas(8) const char bombBodyNames[][64] = {
    "__OTR__textures/runtime/bonus_bomb_body_0",
    "__OTR__textures/runtime/bonus_bomb_body_1",
    "__OTR__textures/runtime/bonus_bomb_body_2",
    "__OTR__textures/runtime/bonus_bomb_body_3"
};
std::array<HDTexture,4> bombBodyArt;
std::array<bool,4> bombBodyAttempted{};
ClassArtwork readBombBody(const char* name) {
    auto t=std::dynamic_pointer_cast<Fast::Texture>(ResourceLoad(name));
    if(!t || !t->ImageData || !t->Width || !t->Height ||
        t->Width>2048 || t->Height>2048) return {};
    if(t->Type!=Fast::TextureType::Palette8bpp) return readClassArtwork(name);
    const size_t count=size_t(t->Width)*t->Height;
    auto pal=ResourceLoad(common_tlut_bomb);
    if(!pal || !pal->GetRawPointer() || pal->GetPointerSize()<512 || t->ImageDataSize<count) return {};
    const auto* palette=static_cast<const uint8_t*>(pal->GetRawPointer());
    ClassArtwork a;
    a.w=t->Width;a.h=t->Height;a.pixels.resize(count*4);
    for(size_t i=0;i<count;++i) {
        const unsigned n=t->ImageData[i]*2;
        const unsigned c=(unsigned(palette[n])<<8)|palette[n+1];
        a.pixels[4*i]=uint8_t(((c>>11)&31)*255/31);
        a.pixels[4*i+1]=uint8_t(((c>>6)&31)*255/31);
        a.pixels[4*i+2]=uint8_t(((c>>1)&31)*255/31);
        a.pixels[4*i+3]=(c&1)?255:0;
    }
    return a;
}
void addBombRecess(ClassArtwork& a,float cx,float cy,float rx,float ry) {
    for(int y=std::max(0,int(cy-ry-1));y<std::min(a.h,int(cy+ry+2));++y)
        for(int x=std::max(0,int(cx-rx-1));x<std::min(a.w,int(cx+rx+2));++x) {
            auto* p=a.pixels.data()+4*(size_t(y)*a.w+x);
            if(p[3]<200) continue;
            const float dx=(x+.5f-cx)/rx,dy=(y+.5f-cy)/ry;
            const float r=std::sqrt(dx*dx+dy*dy);
            if(r>1.1f) continue;
            // Keep the rim in the current body color (black or yellow).
            // A small light lower lip and dark upper edge suggest depth.
            const float core=std::clamp((.76f-r)*5.0f,0.0f,1.0f);
            const float rim=std::clamp((1.1f-r)*5.0f,0.0f,1.0f)*(1.0f-core);
            for(int c=0;c<3;++c) {
                const float edge=dy>0 ? std::min(255.0f,p[c]*.76f+42.0f):p[c]*.50f;
                const float value=p[c]*(1.0f-core-rim)+(c==2?13.0f:8.0f)*core+edge*rim;
                p[c]=uint8_t(std::clamp(value,0.0f,255.0f));
            }
        }
}
}
extern "C" const char* BonusBomb_BodyTexture(int frame) {
    frame&=3;
    if(!bombBodyAttempted[frame]) {
        bombBodyAttempted[frame]=true;
        auto a=readBombBody(common_texture_bomb[frame]);
        if(a.w && a.h) {
            // Locate the opaque sprite's bounds, excluding transparent padding.
            int l=a.w,r=-1,t=a.h,b=-1;
            for(int y=0;y<a.h;++y) for(int x=0;x<a.w;++x) if(a.at(x,y)[3]>128) {
                l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);
            }
            if(r>l && b>t) {
                const float w=float(r-l+1),h=float(b-t+1);
                addBombRecess(a,l+w*.29f,t+h*.65f,std::max(1.0f,w*.066f),std::max(1.0f,h*.072f));
                addBombRecess(a,l+w*.71f,t+h*.65f,std::max(1.0f,w*.066f),std::max(1.0f,h*.072f));
                auto init=std::make_shared<Ship::ResourceInitData>();
                init->Path=bombBodyNames[frame]+7;
                auto tex=std::make_shared<Fast::Texture>(init);
                tex->Width=a.w;tex->Height=a.h;tex->Type=Fast::TextureType::RGBA32bpp;
                tex->Flags=TEX_FLAG_LOAD_AS_IMG;tex->ImageDataSize=uint32_t(a.pixels.size());
                tex->ImageData=new uint8_t[tex->ImageDataSize];
                std::memcpy(tex->ImageData,a.pixels.data(),tex->ImageDataSize);
                bombBodyArt[frame]=tex;
            }
        }
    }
    const auto& tex=bombBodyArt[frame];
    if(!tex) return common_texture_bomb[frame];
    auto rm=Ship::Context::GetRawInstance()->GetResourceManager();
    const char* path=bombBodyNames[frame]+7;
    if(rm->GetCachedResource(path,true)!=tex) rm->CacheExternalResource(path,tex);
    return bombBodyNames[frame];
}
