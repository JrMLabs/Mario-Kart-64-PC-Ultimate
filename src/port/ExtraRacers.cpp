#include "ExtraRacers.h"
#include "Engine.h"
#include "LocalMultiplayer.h"
#include "resource/type/ResourceType.h"
#include "ship/resource/archive/Archive.h"
#include <fast/Fast3dGui.h>
#include <libultraship.h>

extern "C" {
#include "main.h"
#include "menus.h"
#include "code_800029B0.h"
#include "audio/external.h"
#include "audio/internal.h"
#include "audio/load.h"
}

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <random>
#include <spdlog/spdlog.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {
constexpr char cpuCvar[] = "gExtraRacers.IncludeCPU";
constexpr char manifestPath[] = "extra_racers/manifest.json";
constexpr std::string_view assetTag = "__OTR__";
constexpr std::array<std::string_view, 8> baseNames = {
    "mario", "luigi", "yoshi", "toad", "donkeykong", "wario", "peach", "bowser",
};
constexpr std::array<const char*, 8> baseLabels = {
    "Mario", "Luigi", "Yoshi", "Toad", "Donkey Kong", "Wario", "Peach", "Bowser",
};
constexpr std::array<int, 8> baseOrder = { 0, 1, 6, 3, 2, 4, 5, 7 };
constexpr size_t nativePlayers = 4;
constexpr size_t kartFrameSize = 64 * 64;
constexpr size_t voiceClipCount = 16;
constexpr size_t fullSfxBankCount = 127;

struct Racer {
    int base;
    std::string name;
    std::string prefix;
    std::string portrait;
    std::shared_ptr<Ship::IResource> voiceBank;
    std::array<Instrument*, voiceClipCount> voices{};
    std::vector<Instrument*> bankPrograms;
    int fallbackBase = 0;
    std::unordered_map<std::string, std::shared_ptr<Fast::Texture>> kartTextures;
};

struct Pick {
    int base = -1;
    Racer* racer = nullptr;
};

std::vector<Racer> racers;
std::unordered_set<std::string> unavailablePortraits;
std::array<Pick, MAX_HUMAN_PLAYERS> pending;
std::array<Racer*, MAX_HUMAN_PLAYERS> selected{};
std::array<Racer*, NUM_RACERS> raceRacers{};
std::array<std::atomic<unsigned int>, CHANNELS_MAX> voiceChannels{};
bool raceEnabled = false;
bool includeCpu = false;
bool wasSelecting = false;
size_t cpuSlot = 0;

auto ArchiveManager() {
    return GameEngine::Instance->context->GetResourceManager()->GetArchiveManager();
}

bool IsNativeSelection() {
    return MultiplayerOptions_CanChange() &&
           (gMenuSelection == CHARACTER_SELECT_MENU || gMenuSelection == PLAYER_SELECT_MENU_FROM_QUIT);
}

void LoadManifest(const std::shared_ptr<Ship::Archive>& archive) {
    if (!archive || !archive->HasFile(manifestPath)) return;
    auto file = archive->LoadFile(manifestPath);
    if (!file || !file->Buffer) return;

    auto manifest = nlohmann::json::parse(file->Buffer->begin(), file->Buffer->end(), nullptr, false);
    if (!manifest.is_array()) return;

    auto manager = ArchiveManager();
    for (const auto& entry : manifest) {
        if (!entry.is_object() || !entry.contains("base") || !entry["base"].is_number_integer() ||
            !entry.contains("name") || !entry["name"].is_string() ||
            !entry.contains("mod") || !entry["mod"].is_string()) continue;

        const auto base = entry["base"].get<int64_t>();
        const auto& name = entry["name"].get_ref<const std::string&>();
        const auto& mod = entry["mod"].get_ref<const std::string&>();
        if (base < 0 || base >= static_cast<int64_t>(baseNames.size()) ||
            name.empty() || name.size() > 96 || mod.empty() ||
            mod.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::string::npos)
            continue;

        const std::string baseName(baseNames[base]);
        const std::string prefix = std::string("extra_racers/") + mod + "/";
        if (std::any_of(racers.begin(), racers.end(), [&](const Racer& racer) {
            return racer.base == base && racer.prefix == prefix;
        })) continue;

        const std::string kart = prefix + "textures/karts/" + baseName + "_kart/" + baseName + "_kart_";
        if (!archive->HasFile(kart + "palette") || !archive->HasFile(kart + "frame000_wheel0")) continue;

        const std::string voice = std::string("extra_racers/audio/") + mod + "/bank";
        auto bank = manager->HasFile(voice)
            ? GameEngine::Instance->context->GetResourceManager()->LoadResource(voice, true)
            : nullptr;
        if (bank && bank->GetInitData()->Type != static_cast<uint32_t>(SF64::ResourceType::Bank)) bank.reset();
        // A number of standalone packs reuse the Pokémon manifest's labels.
        const std::string label = mod == "deluxe" || mod == "dragonball" || mod == "pokemon" ||
                                  mod == "dio" || mod == "jotaro" ? name : mod + " " + std::to_string(base + 1);
        racers.push_back({ static_cast<int>(base), label, prefix, prefix + baseName + "/portrait", bank, {}, {}, 0, {} });
    }
}

// The supplied standalone packs contain 15/16 clips indexed by SFX slot.
 // The other packs contain an entire 127-program bank 0, including native
 // effects and looped samples. Those must be indexed by the sequence's
 // actual instrument program, never by characterId * 16 + clip.
static bool ValidVoice(const Instrument* voice) {
    const auto* sample = voice ? voice->normalNotesSound.sample : nullptr;
    return voice && voice->envelope && sample && sample->sampleAddr &&
           sample->sampleSize > 0 && sample->loop && sample->book && sample->book->book &&
           std::isfinite(voice->normalNotesSound.tuning) && voice->normalNotesSound.tuning > 0.0f;
}

void AssignVoices() {
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> pick(0, static_cast<int>(baseNames.size()) - 1);
    for (auto& racer : racers) {
        racer.voices.fill(nullptr);
        racer.bankPrograms.clear();
        const auto* bank = racer.voiceBank
            ? static_cast<const CtlEntry*>(racer.voiceBank->GetRawPointer()) : nullptr;
        size_t valid = 0;
        racer.fallbackBase = pick(rng);
        if (bank && bank->instruments && bank->bankId == 0 &&
            bank->numInstruments == fullSfxBankCount) {
            racer.bankPrograms.resize(fullSfxBankCount, nullptr);
            for (size_t program = 0; program < fullSfxBankCount; ++program) {
                if (ValidVoice(bank->instruments[program])) {
                    racer.bankPrograms[program] = bank->instruments[program];
                    ++valid;
                }
            }
            if (valid) {
                SPDLOG_INFO("Racer voice: {} ({}) - full SFX bank, {}/{} valid programs, native program mapping",
                            racer.name, racer.prefix, valid, fullSfxBankCount);
                continue;
            }
            racer.bankPrograms.clear();
        } else if (bank && bank->instruments && bank->numInstruments <= voiceClipCount) {
            for (size_t clip = 0; clip < bank->numInstruments; ++clip) {
                if (ValidVoice(bank->instruments[clip])) {
                    racer.voices[clip] = bank->instruments[clip];
                    ++valid;
                }
            }
        }
        SPDLOG_INFO("Racer voice: {} ({}) - standalone, {}/{} valid slots, missing slots use {}",
                    racer.name, racer.prefix, valid, voiceClipCount, baseLabels[racer.fallbackBase]);
    }
}

std::shared_ptr<Fast::Texture> LoadTexture(const std::string& path) {
    auto manager = GameEngine::Instance->context->GetResourceManager();
    if (!manager->GetArchiveManager()->HasFile(path)) return nullptr;
    return std::dynamic_pointer_cast<Fast::Texture>(manager->LoadResource(path, true));
}

ImTextureID Portrait(const std::string& path, Fast::Fast3dGui& gui) {
    if (gui.HasTextureByName(path)) return gui.GetTextureByName(path);
    if (unavailablePortraits.contains(path)) return {};

    const auto texture = LoadTexture(path);
    if (texture && texture->ImageData && texture->Width && texture->Height) {
        const size_t pixels = static_cast<size_t>(texture->Width) * texture->Height;
        const bool rgba32 = texture->Type == Fast::TextureType::RGBA32bpp ||
                            (texture->Flags & TEX_FLAG_LOAD_AS_RAW) != 0;
        const bool rgba16 = texture->Type == Fast::TextureType::RGBA16bpp;
        if ((rgba32 || rgba16) && pixels <= texture->ImageDataSize / (rgba32 ? 4 : 2)) {
            gui.LoadGuiTexture(path, *texture);
            if (const auto id = gui.GetTextureByName(path)) return id;
        }
    }

    unavailablePortraits.insert(path);
    SPDLOG_WARN("Could not load racer portrait: {}", path);
    return {};
}

const char* KartPixels(int player, const char* original, Fast::TextureType type, size_t size) {
    if (gGamestate != RACING || player < 0 || player >= NUM_RACERS || !raceRacers[player] || !original ||
        !std::string_view(original).starts_with("__OTR__textures/karts/")) return nullptr;

    auto* racer = raceRacers[player];
    auto [asset, added] = racer->kartTextures.try_emplace(original);
    if (added) {
        const auto path = racer->prefix + (original + assetTag.size());
        auto texture = LoadTexture(path);
        if (texture && texture->ImageData && texture->ImageDataSize == size && texture->Type == type &&
            texture->Flags == 0 &&
            (type != Fast::TextureType::Palette8bpp || (texture->Width == 64 && texture->Height == 64))) {
            asset->second = std::move(texture);
        } else {
            SPDLOG_WARN("Could not load racer kart texture: {}", path);
        }
    }
    return asset->second ? reinterpret_cast<const char*>(asset->second->ImageData) : nullptr;
}
}

void ExtraRacers::Load() {
    racers.clear();
    unavailablePortraits.clear();
    pending.fill({});
    selected.fill(nullptr);
    raceRacers.fill(nullptr);
    for (auto& channel : voiceChannels) channel.store(0, std::memory_order_relaxed);
    auto archives = ArchiveManager()->GetArchives();
    if (archives) {
        for (const auto& archive : *archives) LoadManifest(archive);
    }
    AssignVoices();
}

void ExtraRacers::DrawCharacterSelect(bool visible) {
    const int expandedPlayer = LocalMP_NextCharacterPlayer();
    const bool selecting = expandedPlayer >= -1 ||
                           (IsNativeSelection() && gPlayerSelectMenuSelection == PLAYER_SELECT_MENU_MAIN);
    if (!selecting) {
        wasSelecting = false;
        return;
    }
    if (!wasSelecting) {
        selected.fill(nullptr);
        pending.fill({});
    }
    wasSelecting = true;
    if (!visible || racers.empty()) return;

    if (expandedPlayer == -1) return;
    size_t player = expandedPlayer >= 0 ? expandedPlayer : 0;
    if (expandedPlayer < 0) {
        while (player < nativePlayers &&
               (gCharacterGridSelections[player] == 0 || gCharacterGridIsSelected[player])) ++player;
        if (player == nativePlayers) return;
    }

    auto gui = std::dynamic_pointer_cast<Fast::Fast3dGui>(
        Ship::Context::GetRawInstance()->GetWindow()->GetGui());
    if (!gui) return;

    const auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x * .82f, viewport->WorkSize.y * .72f), ImGuiCond_Always);
    if (ImGui::Begin("Choose a racer", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking)) {
        ImGui::Text("Player %d", static_cast<int>(player) + 1);
        const auto width = ImGui::GetContentRegionAvail().x;
        const auto spacing = ImGui::GetStyle().ItemSpacing.x;
        const auto pad = ImGui::GetStyle().FramePadding.x * 2;
        const int columns = std::clamp(static_cast<int>(width / 78.f), 2, 12);
        const float tile = std::max(16.f, (width - (columns - 1) * spacing) / columns - pad - 1.f);
        int index = 0;
        auto button = [&](int base, Racer* racer, const std::string& path, const char* label) {
            if (index % columns != 0) ImGui::SameLine();
            ImGui::PushID(index++);
            ImTextureID image = Portrait(path, *gui);
            const bool pressed = image ? ImGui::ImageButton("portrait", image, ImVec2(tile, tile))
                                       : ImGui::Button(label, ImVec2(tile + pad, tile + pad));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", label);
            if (pressed) pending[player] = { base, racer };
            ImGui::PopID();
        };
        for (int base : baseOrder) {
            button(base, nullptr, std::string("textures/player_selection/") + std::string(baseNames[base]) +
                                   "_face_00", baseLabels[base]);
        }
        for (auto& racer : racers) button(racer.base, &racer, racer.portrait, racer.name.c_str());
    }
    ImGui::End();
}

extern "C" int ExtraRacers_TakeCharacterPick(int player) {
    if (player < 0 || player >= static_cast<int>(pending.size())) return -1;
    auto& pick = pending[player];
    if (pick.base < 0) return -1;
    selected[player] = pick.racer;
    const int base = pick.base;
    pick = {};
    return base;
}

extern "C" void ExtraRacers_ClearCharacterPick(int player) {
    if (player >= 0 && player < static_cast<int>(selected.size())) selected[player] = nullptr;
}

extern "C" void ExtraRacers_BeginRace(int enabled) {
    raceEnabled = enabled != 0;
    includeCpu = raceEnabled && CVarGetInteger(cpuCvar, 1) && !racers.empty();
    raceRacers.fill(nullptr);
    cpuSlot = 0;
}

extern "C" int ExtraRacers_SpawnCharacter(int player, int normalCharacter, int playerType) {
    if (!raceEnabled || gGamestate != RACING || player < 0 || player >= NUM_RACERS ||
        !(playerType & PLAYER_EXISTS)) return normalCharacter;

    Racer* racer = nullptr;
    if ((playerType & PLAYER_HUMAN) && !(playerType & PLAYER_CPU) && player < MAX_HUMAN_PLAYERS) {
        racer = selected[player];
    } else if (includeCpu && (playerType & PLAYER_CPU)) {
        const size_t slot = cpuSlot++;
        if (slot % 2 == 0) racer = &racers[(slot / 2 + static_cast<unsigned>(gCurrentCourseId)) % racers.size()];
    }
    raceRacers[player] = racer;
    return racer ? racer->base : normalCharacter;
}

extern "C" const char* ExtraRacers_KartFrame(int player, const char* original) {
    // Fast3D's OTR signature check can reject tagged heap string pointers on Android ARM64.
    // Send it the validated CI8 pixels directly and keep the owning resource alive.
    const auto* pixels = KartPixels(player, original, Fast::TextureType::Palette8bpp, kartFrameSize);
    return pixels ? pixels : original;
}

extern "C" const char* ExtraRacers_KartPalette(int player, const char* original, size_t size) {
    return KartPixels(player, original, Fast::TextureType::RGBA16bpp, size);
}

extern "C" const char* ExtraRacers_Name(int player, const char* original) {
    return player >= 0 && player < NUM_RACERS && raceRacers[player]
        ? raceRacers[player]->name.c_str() : original;
}

static const Racer* VoiceRacer(int player) {
    if (player >= 0 && player < NUM_RACERS && gGamestate == RACING) return raceRacers[player];
    if (player >= 0 && player < MAX_HUMAN_PLAYERS && (IsNativeSelection() || LocalMP_NextCharacterPlayer() >= -1)) {
        return selected[player];
    }
    return nullptr;
}

extern "C" bool ExtraRacers_HasVoice(int player) {
    // Even a character without a voice pack has a stock fallback.
    return VoiceRacer(player) != nullptr;
}

extern "C" unsigned int ExtraRacers_ResolveVoice(int player, int soundId) {
    // The low byte is the native SFX id. The upper bits identify an immutable
    // custom instrument (zero = native). Do not change audio-thread state here:
    // the sound id and instrument must travel in the same queued command.
    unsigned int token = 0;
    const auto* racer = VoiceRacer(player);
    if (racer && soundId >= 0 && soundId < 0x80 && (soundId >> 4) == racer->base) {
        const int clip = soundId & 0x0F;
        if (!racer->bankPrograms.empty() || racer->voices[clip]) {
            token = static_cast<unsigned int>((racer - racers.data()) * voiceClipCount + clip + 1);
        } else {
            soundId = racer->fallbackBase * 16 + clip;
        }
    }
    return (token << 8) | (static_cast<unsigned int>(soundId) & 0xFF);
}

extern "C" void ExtraRacers_ApplyVoiceCommand(int channel, unsigned int command) {
    if (channel < 0 || channel >= CHANNELS_MAX) return;
    voiceChannels[channel].store(command >> 8, std::memory_order_release);
}

extern "C" Instrument* ExtraRacers_VoiceInstrument(const SequenceChannel* channel, int nativeProgram) {
    if (channel->seqPlayer != &gSequencePlayers[SEQ_PLAYER_SFX]) return nullptr;
    for (int i = 0; i < CHANNELS_MAX; ++i) {
        if (channel->seqPlayer->channels[i] != channel) continue;
        const unsigned int token = voiceChannels[i].load(std::memory_order_acquire);
        if (!token) return nullptr;
        const size_t slot = token - 1;
        const size_t racerIndex = slot / voiceClipCount;
        if (racerIndex >= racers.size()) return nullptr;
        const auto& racer = racers[racerIndex];
        if (!racer.bankPrograms.empty()) {
            // Complete replacement bank 0: preserve the script's program.
            // If unavailable, let the original game play its native instrument.
            if (channel->bankId != 0 || nativeProgram < 0 ||
                static_cast<size_t>(nativeProgram) >= racer.bankPrograms.size()) return nullptr;
            return racer.bankPrograms[nativeProgram];
        }
        return racer.voices[slot % voiceClipCount];
    }
    return nullptr;
}
