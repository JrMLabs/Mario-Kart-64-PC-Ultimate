#include "TrackBrowser.h"
#include "port/Engine.h"
#include "engine/editor/SceneManager.h"
#include "engine/tracks/CustomTrack.h"
#include "code_800029B0.h"
#include "defines.h"
#include "main.h"
#include <imgui.h>
#include "fast/resource/type/Texture.h"

TrackBrowser* TrackBrowser::Instance;

namespace {
constexpr const char* ampedCourses[AMPED_UP_CUP_COUNT][4] = {
    { "amped:course_01", "amped:course_02", "amped:course_03", "amped:course_04" },
    { "amped:course_05", "amped:course_06", "amped:course_07", "amped:course_08" },
    { "amped:course_09", "amped:course_10", "amped:course_11", "amped:course_12" },
    { "amped:course_13", "amped:course_14", "amped:course_15", "amped:course_16" },
};
constexpr const char* ampedCupNames[] = { "AMPED UP 1", "AMPED UP 2", "AMPED UP 3", "AMPED UP 4" };
bool ampedAvailable = false;

const char* AmpedCourseId(size_t cup, size_t course) {
    return cup < std::size(ampedCourses) && course < std::size(ampedCourses[cup]) ? ampedCourses[cup][course] : nullptr;
}
}

extern "C" bool AmpedUp_IsAvailable(void) {
    return ampedAvailable;
}

extern "C" bool AmpedUp_IsEnabled(void) {
    return ampedAvailable && CVarGetInteger(CVAR_AMPED_UP_GP, 1) != 0;
}

extern "C" int AmpedUp_MoveCup(int cup, bool* amped, int direction, int normalCount, bool grandPrix) {
    const bool includeAmped = grandPrix && AmpedUp_IsEnabled();
    const int position = (*amped && includeAmped ? normalCount : 0) + cup;
    const int count = normalCount + (includeAmped ? AMPED_UP_CUP_COUNT : 0);
    const int next = std::clamp(position + direction, 0, count - 1);
    *amped = next >= normalCount;
    return *amped ? next - normalCount : next;
}

extern "C" bool AmpedUp_IsActive(void) {
    return gModeSelection == GRAND_PRIX && !gDemoMode && AmpedUp_IsEnabled() && GetWorld()->AmpedCupSelected;
}

extern "C" const char* AmpedUp_GetCupName(size_t cup) {
    return cup < std::size(ampedCupNames) ? ampedCupNames[cup] : "";
}

extern "C" const char* AmpedUp_GetCourseName(size_t cup, size_t course) {
    const char* id = AmpedCourseId(cup, course);
    const auto* info = id ? gTrackRegistry.GetInfo(id) : nullptr;
    return info ? info->Name.c_str() : "";
}

extern "C" const char* AmpedUp_GetCoursePreview(size_t cup, size_t course, uint16_t* width, uint16_t* height) {
    const char* id = AmpedCourseId(cup, course);
    const auto* info = id ? gTrackRegistry.GetInfo(id) : nullptr;
    if (!info || info->PreviewTexture.empty()) return nullptr;

    const auto texture = std::dynamic_pointer_cast<Fast::Texture>(ResourceLoad(info->PreviewTexture.c_str()));
    if (!texture || texture->Type != Fast::TextureType::RGBA16bpp || !texture->ImageData ||
        texture->Width == 0 || texture->Height == 0 || texture->Width > 512 || texture->Height > 512 ||
        texture->ImageDataSize < 2u * texture->Width * texture->Height) return nullptr;

    *width = texture->Width;
    *height = texture->Height;
    return info->PreviewTexture.c_str();
}

void TrackBrowser::FindCustomTracks() {
    ampedAvailable = false;
    auto manager = GameEngine::Instance->context->GetResourceManager()->GetArchiveManager();

    auto ptr2 = manager->ListDirectories("tracks/*");
    if (!ptr2) {
        return;
    }
    auto dirs = *ptr2;

    for (const std::string& dir : dirs) {
        std::string name = dir.substr(dir.find_last_of('/') + 1);
        std::string sceneFile = dir + "/scene.json";
        const std::string previewFile = dir + "/menu_preview.rgba16";

        // The track has a valid scene file, add it to the registry
        if (manager->HasFile(sceneFile)) {
            auto archive = manager->GetArchiveFromFile(sceneFile);

            TrackInfo info;
            info.Path = dir;
            TrackEditor::LoadTrackInfo(info, archive, sceneFile);
            if (manager->HasFile(previewFile)) info.PreviewTexture = "__OTR__" + previewFile;
            if (info.ResourceName.empty()) {
                printf("[TrackBrowser] Track has invalid resource name; expected format: author:mod_name");
                info.ResourceName = std::string("mods:") + name;
            }
            printf("[TrackBrowser] Added custom track %s\n", info.Name.c_str());
            gTrackRegistry.Add(info, [info, archive]() {
                auto track = std::make_unique<CustomTrack>();
                track->ResourceName = info.ResourceName;
                track->Archive = archive;
                GetWorld()->SetCurrentTrack(std::move(track));
            });
        } else { // The track does not have a valid scene file
            const std::string file = dir + "/data_track_sections";
            // If the track has a data_track_sections file,
            // then it must at least be a valid track.
            // So lets add it as an uninitialized track.
            if (manager->HasFile(file)) {
                printf("[TrackBrowser] [FindCustomTracks] Found a new custom track!\n");
                printf("  Creating scene.json so the track can be configured in the editor\n");

                TrackInfo info;
                std::string resName = std::string("mods:") + name;
                info.ResourceName = resName;
                info.Name = name;
                info.DebugName = name;
                info.Path = dir;

                // Create the track
                auto archive = manager->GetArchiveFromFile(file);
                auto track = std::make_unique<CustomTrack>();
                track->Archive = archive;
                track->ResourceName = info.ResourceName;
                TrackEditor::SaveLevel(track.get(), static_cast<const TrackInfo*>(&info)); // Write scene file so it will show up in the track browser
                printf("[TrackBrowser] [FindCustomTracks] Saved scene.json to new track!\n");

                // Passing these through seems kinda bad. But it works?
                gTrackRegistry.Add(info, [info, archive]() {
                    auto track = std::make_unique<CustomTrack>();
                    track->Archive = archive;
                    track->ResourceName = info.ResourceName;
                    GetWorld()->SetCurrentTrack(std::move(track));
                });
            } else {
                printf("[TrackBrowser] Track '%s' missing required track files. Cannot add to game\n  Missing %s/data_track_sections file\n", name.c_str(), dir.c_str());
            }
        }
    }

    // Require all courses and their actual geometry before replacing the native cups.
    for (const auto& cup : ampedCourses) {
        for (const char* id : cup) {
            const auto* track = gTrackRegistry.GetInfo(id);
            if (!track || !manager->HasFile(track->Path + "/data_track_sections") ||
                !manager->HasFile(track->Path + "/data_paths")) {
                SPDLOG_ERROR("[AmpedUp] Missing geometry or path resource for {}", id);
                return;
            }
        }
    }
    ampedAvailable = true;
}

extern "C" void TrackBrowser_SetTrack(const char* name) {
    TrackBrowser::Instance->SetTrack(std::string(name));
}

static std::string sCurrentlySelectedTrack = "";
extern "C" void TrackBrowser_SetTrackFromCup(void) {
    auto* world = GetWorld();
    auto* cup = world->GetCurrentCup();
    const auto cupIndex = world->GetCupIndex();
    const char* amped = AmpedUp_IsActive() && cupIndex < world->Cups.size() && world->Cups[cupIndex] == cup
        ? AmpedCourseId(cupIndex, cup->CursorPosition) : nullptr;
    const std::string track = amped ? amped : cup->GetTrack();
    // The regular and Amped cups share the same menu slots, but load different tracks.
    if (track != sCurrentlySelectedTrack || !world->GetTrack() || world->GetTrack()->ResourceName != track) {
        sCurrentlySelectedTrack = track;
        TrackBrowser::Instance->SetTrack(track);
        gCurrentlyLoadedTrackAddr = 0;
    }
}

extern "C" void TrackBrowser_ResetSelectedTrack(void) {
    sCurrentlySelectedTrack = "";
}

extern "C" void TrackBrowser_NextTrack(void) {
    TrackBrowser::Instance->NextTrack();
}

extern "C" void TrackBrowser_PreviousTrack(void) {
    TrackBrowser::Instance->PreviousTrack();
}

extern "C" size_t TrackBrowser_GetTrackIndex(void) {
    return TrackBrowser::Instance->GetTrackIndex();
}

extern "C" const char* TrackBrowser_GetTrackName(void) {
    return TrackBrowser::Instance->GetTrackName();
}

extern "C" const char* TrackBrowser_GetTrackDebugName(void) {
    return TrackBrowser::Instance->GetTrackDebugName();

}

extern "C" const char* TrackBrowser_GetTrackLength(void) {
    return TrackBrowser::Instance->GetTrackLength();
}

extern "C" void TrackBrowser_SetTrackByIdx(size_t trackIndex) {
    TrackBrowser::Instance->SetTrackByIdx(trackIndex);
}

extern "C" const char* TrackBrowser_GetTrackNameByIdx(size_t trackIndex) {
    return TrackBrowser::Instance->GetTrackNameByIdx(trackIndex);
}

extern "C" const char* TrackBrowser_GetTrackDebugNameByIdx(size_t trackIndex) {
    return TrackBrowser::Instance->GetTrackDebugNameByIdx(trackIndex);
}

extern "C" const char* TrackBrowser_GetTrackLengthByIdx(size_t trackIndex) {
    return TrackBrowser::Instance->GetTrackLengthByIdx(trackIndex);
}

extern "C" const char* TrackBrowser_GetMinimapTextureByIdx(size_t trackIndex) {
    return TrackBrowser::Instance->GetMinimapTextureByIdx(trackIndex);
}
