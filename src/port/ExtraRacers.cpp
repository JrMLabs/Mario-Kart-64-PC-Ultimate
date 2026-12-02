#include "ExtraRacers.h"
#include "Engine.h"
#include "LocalMultiplayer.h"
#include "ship/resource/archive/Archive.h"
#include <libultraship.h>

extern "C" {
#include "main.h"
}

#include <algorithm>
#include <array>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {
constexpr char selectionCvar[] = "gExtraRacers.PlayerOne";
constexpr char manifestPath[] = "extra_racers/manifest.json";
constexpr std::string_view assetTag = "__OTR__";
constexpr std::array<std::string_view, 8> baseNames = {
    "mario", "luigi", "yoshi", "toad", "donkeykong", "wario", "peach", "bowser",
};

struct Racer {
    int id;
    int base;
    std::string name;
    std::string prefix;
    std::unordered_map<std::string, std::string> kartPaths;
};

std::vector<Racer> racers;
Racer* activeRacer = nullptr;

auto ArchiveManager() {
    return GameEngine::Instance->context->GetResourceManager()->GetArchiveManager();
}

Racer* FindRacer(int id) {
    auto entry = std::find_if(racers.begin(), racers.end(), [id](const Racer& racer) { return racer.id == id; });
    return entry == racers.end() ? nullptr : &*entry;
}

void SaveSelection(int id) {
    CVarSetInteger(selectionCvar, id);
    CVarSave();
}
}

void ExtraRacers::Load() {
    activeRacer = nullptr;
    racers.clear();
    auto manager = ArchiveManager();
    if (!manager->HasFile(manifestPath)) return;

    auto archive = manager->GetArchiveFromFile(manifestPath);
    auto file = archive ? archive->LoadFile(manifestPath) : nullptr;
    if (!file || !file->Buffer) return;

    auto manifest = nlohmann::json::parse(file->Buffer->begin(), file->Buffer->end(), nullptr, false);
    if (!manifest.is_array()) return;

    for (const auto& entry : manifest) {
        if (!entry.is_object() || !entry.contains("id") || !entry["id"].is_number_integer() ||
            !entry.contains("base") || !entry["base"].is_number_integer() ||
            !entry.contains("name") || !entry["name"].is_string() ||
            !entry.contains("mod") || !entry["mod"].is_string()) continue;

        const auto id = entry["id"].get<int64_t>();
        const auto base = entry["base"].get<int64_t>();
        const auto& name = entry["name"].get_ref<const std::string&>();
        const auto& mod = entry["mod"].get_ref<const std::string&>();
        if (id < 8 || id > 1024 || base < 0 || base >= static_cast<int64_t>(baseNames.size()) ||
            name.empty() || name.size() > 96 || mod.empty() ||
            mod.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::string::npos ||
            FindRacer(static_cast<int>(id))) continue;

        const std::string baseName(baseNames[base]);
        const std::string prefix = std::string("extra_racers/") + mod + "/";
        const std::string kart = prefix + "textures/karts/" + baseName + "_kart/" + baseName + "_kart_";
        if (!manager->HasFile(kart + "palette") || !manager->HasFile(kart + "frame000_wheel0")) continue;

        racers.push_back({ static_cast<int>(id), static_cast<int>(base), name, prefix, {} });
    }
}

void ExtraRacers::DrawPicker() {
    if (racers.empty()) {
        ImGui::TextWrapped("Import ExtraRacers.o2r in Mods, then restart the game.");
        return;
    }

    const Racer* selected = FindRacer(CVarGetInteger(selectionCvar, 0));
    ImGui::TextWrapped("Choose before starting a local Grand Prix or VS race.");
    ImGui::BeginDisabled(!MultiplayerOptions_CanChange());
    if (ImGui::BeginCombo("Player 1", selected ? selected->name.c_str() : "Game selection")) {
        if (ImGui::Selectable("Game selection", !selected)) SaveSelection(0);
        for (const auto& racer : racers) {
            ImGui::PushID(racer.id);
            if (ImGui::Selectable(racer.name.c_str(), selected == &racer)) SaveSelection(racer.id);
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
}

extern "C" void ExtraRacers_BeginRace(int enabled) {
    activeRacer = enabled ? FindRacer(CVarGetInteger(selectionCvar, 0)) : nullptr;
}

extern "C" int ExtraRacers_BaseCharacter(int player, int normalCharacter) {
    return gGamestate == RACING && player == 0 && activeRacer ? activeRacer->base : normalCharacter;
}

extern "C" const char* ExtraRacers_KartAsset(int player, const char* original) {
    if (gGamestate != RACING || player != 0 || !activeRacer || !original ||
        !std::string_view(original).starts_with("__OTR__textures/karts/")) return original;

    auto [asset, added] = activeRacer->kartPaths.try_emplace(original);
    if (added) {
        const auto path = activeRacer->prefix + (original + assetTag.size());
        if (ArchiveManager()->HasFile(path)) asset->second = std::string(assetTag) + path;
    }
    return asset->second.empty() ? original : asset->second.c_str();
}
