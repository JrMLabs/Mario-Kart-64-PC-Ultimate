#include "SceneManager.h"

#include "port/Game.h"
#include "engine/CoreMath.h"
#include "engine/World.h"
#include "GameObject.h"

#include <iostream>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <optional> // Must be before json.hpp
#include <nlohmann/json.hpp>
#include "port/Engine.h"
#include <ship/resource/type/Json.h>
#include "port/resource/type/Minimap.h"
#include "engine/tracks/CustomTrack.h"
#include <ship/resource/File.h>
#include "port/resource/type/ResourceType.h"

#include "engine/vehicles/Train.h"

#include "engine/actors/Finishline.h"
#include "engine/objects/Object.h"
#include "engine/objects/Thwomp.h"
#include "engine/objects/Snowman.h"
#include "engine/cameras/TourCamera.h"
#include "port/resource/type/TrackPathPointData.h"

extern "C" {
#include "common_structs.h"
#include "racing/actors.h"
#include "actor_types.h"
#include "code_80005FD0.h"
#include "code_800029B0.h"
#include "racing/render_courses.h"
}

namespace TrackEditor {
    void SaveLevel(Track* track, const TrackInfo* info) {
        nlohmann::json data;

        /**
         * Save track properties, static mesh actors, actors, and tour camera
         */
        try {
            data["Props"] = track->Props.to_json();
            data["Props"]["ResourceName"] = track->ResourceName.c_str();
        } catch (...) {
            SPDLOG_ERROR("[SceneManager] [SaveLevel] Failed serializing track Props");
        }

        try {
            nlohmann::json staticMesh;
            SaveStaticMeshActors(staticMesh);
            data["StaticMeshActors"] = staticMesh;
        } catch (...) {
            SPDLOG_ERROR("[SceneManager] [SaveLevel] Failed serializing StaticMeshActors");
        }


        nlohmann::json actors;
        SaveActors(actors);
        data["Actors"] = actors;


        if (track->TourShots.size() != 0) {
            nlohmann::json tour;
            SaveTour(track, tour);
            data["Tour"] = tour;
        }

        nlohmann::json fog;
        SaveFog(fog);
        data["Fog"] = fog;

        if (nullptr == track->Archive) {
            SPDLOG_INFO("[SceneManager] [SaveLevel] Track archive nullptr");
            return;
        }

        /**
         * Write data to file
         */
        try {
            std::string jsonStr = data.dump(2);
            std::vector<uint8_t> bytes; // Turn the str into raw data
            bytes.assign(jsonStr.begin(), jsonStr.end());

            std::string sceneFile = info->Path + "/scene.json";

            Ship::ResourceIdentifier id(sceneFile, 0, track->Archive);
            // Write file to disk
            auto rm = GameEngine::Instance->context->GetResourceManager();
            bool wrote = rm->WriteResource(id, bytes, true);
            if (!wrote) {
                SPDLOG_INFO("[SceneManager] [SaveLevel] Failed to write scene file!");
            }
        } catch (const nlohmann::json::exception& e) {
            SPDLOG_INFO("[SceneManager] [SaveLevel] JSON error during dump: {}", e.what());
        }
    }

    /** Do not use GetWorld()->CurrentCourse during loading! The current track is not guaranteed! **/
    void LoadTrackDataFromJson(Track* track, const std::string& trackPath) {
        SPDLOG_INFO("[SceneManager] [LoadTrackDataFromJson] Loading Track SceneFile...");

        if (trackPath.empty()) {
            SPDLOG_INFO("  Unable to load track. trackPath empty.");
            return;
        }

        std::string sceneFile = trackPath + "/scene.json";
        if ((nullptr == track) || (nullptr == track->Archive)) {
            SPDLOG_INFO("  Failed to load scenefile, track or archive were null");
            return;
        }

        /* 
         * Manually loading a custom asset file (scene.json) with no extractor class means that
         * the init data needs to be manually populated
         */
        auto initData = std::make_shared<Ship::ResourceInitData>();
        initData->Parent = track->Archive;
        initData->Format = RESOURCE_FORMAT_BINARY;
        initData->ByteOrder = Ship::Endianness::Little;
        initData->Type = static_cast<uint32_t>(Ship::ResourceType::Json);
        initData->ResourceVersion = 0;

        // Load the scene file and return the json data
        Ship::ResourceIdentifier id(sceneFile, 0, track->Archive);
        nlohmann::json data = std::static_pointer_cast<Ship::Json>(
            GameEngine::Instance->context->GetResourceManager()->LoadResource(id, true, initData))->Data;

        // Check that the data is valid
        if (data.is_null() || !data.is_object() || data.empty()) {
            SPDLOG_INFO("  Scenefile corrupted or contained no data");
            return;
        }

        SPDLOG_INFO("  Loading Props, Actors, Static Mesh Actors, and Tour...");

        // Load the Props, and populate actors
        LoadProps(track, data);
        LoadPaths(track, trackPath);
        LoadMinimap(track, trackPath);
        LoadActors(track, data);
        LoadStaticMeshActors(track, data);
        LoadTour(track, data);
        LoadCustomTrackEffects(track, data, trackPath);
        SPDLOG_INFO("[SceneManager] [LoadTrackDataFromJson] SceneFile Loaded!\n");
    }

    void LoadTrackInfo(TrackInfo& info, std::shared_ptr<Ship::Archive> archive, std::string sceneFile) {
        if (nullptr == archive) {
            SPDLOG_INFO("[SceneManager] [LoadTrackDataFromJson] Failed to load scenefile, track or rootarchive were null");
            return;
        }
        SPDLOG_INFO("[SceneManager] [LoadTrackInfo] Loading TrackInfo...");

        /* 
         * Manually loading a custom asset file (scene.json) with no extractor class means that
         * the init data needs to be manually populated
         */
        auto initData = std::make_shared<Ship::ResourceInitData>();
        initData->Parent = archive;
        initData->Format = RESOURCE_FORMAT_BINARY;
        initData->ByteOrder = Ship::Endianness::Little;
        initData->Type = static_cast<uint32_t>(Ship::ResourceType::Json);
        initData->ResourceVersion = 0;

        // Load the scene file and return the json data
        Ship::ResourceIdentifier id(sceneFile, 0, archive);
        nlohmann::json data = std::static_pointer_cast<Ship::Json>(
            GameEngine::Instance->context->GetResourceManager()->LoadResource(id, true, initData))->Data;

        // Check that the data is valid
        if (data.is_null() || !data.is_object() || data.empty()) {
            SPDLOG_INFO("[SceneManager] [LoadTrackInfo] Scenefile corrupted or contained no data");
            return;
        }

        LoadTrackInfoData(info, data);

        SPDLOG_INFO("[SceneManager] [LoadTrackInfo] Loaded TrackInfo!\n");
    }

    void Load_AddStaticMeshActor(const nlohmann::json& actorJson) {
        GetWorld()->StaticMeshActors.push_back(std::make_unique<StaticMeshActor>("", FVector(0, 0, 0), IRotator(0, 0, 0), FVector(1, 1, 1), "", nullptr));
        auto& actor = GetWorld()->StaticMeshActors.back();
        actor->from_json(actorJson);

        printf("After from_json: Pos(%f, %f, %f), Name: %s, Model: %s\n", 
        actor->Pos.x, actor->Pos.y, actor->Pos.z, actor->Name.c_str(), actor->Model.c_str());
    }

    void LoadMinimap(Track* track, std::string filePath) {
        std::string minimapPath = filePath + "/minimap.png";
        SPDLOG_INFO("  Loading {} minimap...", filePath);

        /* 
        * Manually loading a custom asset file with no extractor class means that
        * the init data needs to be manually populated
        */
        auto initData = std::make_shared<Ship::ResourceInitData>();
        initData->Parent = track->Archive;
        initData->Format = RESOURCE_FORMAT_BINARY;
        initData->ByteOrder = Ship::Endianness::Little;
        initData->Type = static_cast<uint32_t>(MK64::ResourceType::Minimap);
        initData->ResourceVersion = 0;

        Ship::ResourceIdentifier id(minimapPath, 0, track->Archive);
        track->CustomMinimap = std::dynamic_pointer_cast<MK64::Minimap>(
            GameEngine::Instance->context->GetResourceManager()->LoadResource(id, true, initData));

        if (track->CustomMinimap) {
            SPDLOG_INFO("  Minimap Loaded!");
            const MK64::MinimapTexture& texture = track->CustomMinimap->Texture;
            track->Props.Minimap.Texture = reinterpret_cast<const char*>(texture.Data.get());
            track->Props.Minimap.Width = track->Props.Minimap.TextureWidth = texture.Width;
            track->Props.Minimap.Height = track->Props.Minimap.TextureHeight = texture.Height;
        } else { // Fallback
            SetDefaultMinimap(track);
        }
    }

    // Sets the default minimap if none has been set
    void SetDefaultMinimap(Track* track) {
        track->CustomMinimap.reset();
        track->Props.Minimap.TextureWidth = 0;
        track->Props.Minimap.TextureHeight = 0;
        track->Props.Minimap.Texture = minimap_mario_raceway;
        track->Props.Minimap.Width = ResourceGetTexWidthByName(track->Props.Minimap.Texture);
        track->Props.Minimap.Height = ResourceGetTexHeightByName(track->Props.Minimap.Texture);
        SPDLOG_INFO("  No minimap found! Falling back to default minimap");
    }

    void SaveActors(nlohmann::json& actorList) {
        for (const auto& actor : GetWorld()->Actors) {
            SpawnParams params{};
            bool alreadyProcessed = false;

            // Only some actors are supported for saving.
            // Bananas and stuff don't make sense to be saved.
            switch(actor->Type) {
                case ACTOR_ITEM_BOX:
                case ACTOR_FAKE_ITEM_BOX:
                case ACTOR_TREE_MARIO_RACEWAY:
                case ACTOR_TREE_YOSHI_VALLEY:
                case ACTOR_TREE_ROYAL_RACEWAY:
                case ACTOR_TREE_MOO_MOO_FARM:
                case ACTOR_PALM_TREE:
                case ACTOR_TREE_LUIGI_RACEWAY: // A plant?
                case ACTOR_UNKNOWN_0x1B:
                case ACTOR_TREE_PEACH_CASTLE:
                case ACTOR_TREE_FRAPPE_SNOWLAND:
                case ACTOR_CACTUS1_KALAMARI_DESERT:
                case ACTOR_CACTUS2_KALAMARI_DESERT:
                case ACTOR_CACTUS3_KALAMARI_DESERT:
                case ACTOR_BUSH_BOWSERS_CASTLE:
                    params.Name = get_actor_resource_location_name(actor->Type);
                    params.Location = FVector(actor->Pos[0], actor->Pos[1], actor->Pos[2]);
                    if (!params.Name.empty()) {
                        actorList.push_back(params.to_json());
                    }
                    alreadyProcessed = true;
                    break;
                case ACTOR_PIRANHA_PLANT:
                    params.Name = get_actor_resource_location_name(actor->Type);
                    params.Location = FVector(actor->Pos[0], actor->Pos[1], actor->Pos[2]);
                    // params.Type = // Need this to use royal raceway version
                    actorList.push_back(params.to_json());
                    alreadyProcessed = true;
                    break;
                case ACTOR_YOSHI_EGG:
                    params.Name = get_actor_resource_location_name(actor->Type);
                    params.Location = FVector(actor->Velocity[0], actor->Pos[1], actor->Velocity[2]); // Velocity is pathCenter
                    if (!params.Name.empty()) {
                        actorList.push_back(params.to_json());
                    }
                    alreadyProcessed = true;
                    break;
            }

            if (!alreadyProcessed) {
                actor->SetSpawnParams(params);
                if (!params.Name.empty()) {
                    if (AFinishline* finishline = dynamic_cast<AFinishline*>(actor.get())) {
                        if (finishline->bIsFinishline == true) {
                            continue; // Do not add the default spawn finishline
                        }
                    }
                    actorList.push_back(params.to_json());
                }
            }
        }

        for (const auto& object : GetWorld()->Objects) {
            SpawnParams params;
            object->SetSpawnParams(params);

            // Unimplemented objects should not be added to the SpawnList
            // The name field is required. If not set, then its not implemented yet.
            if (!params.Name.empty()) {
                actorList.push_back(params.to_json());
            }
        }
    }

    void SaveStaticMeshActors(nlohmann::json& actorList) {
        for (const auto& mesh : GetWorld()->StaticMeshActors) {
            actorList.push_back(mesh->to_json());
        }
    }

    void SaveTour(Track* track, nlohmann::json& tour) {
        tour["Enabled"] = track->bTourEnabled;

        // Camera shots
        tour["Shots"] = nlohmann::json::array();
        for (const auto& shot : track->TourShots) {
            tour["Shots"].push_back(ToJson(shot));
        }
    }

    void SaveFog(nlohmann::json& fog) {
        fog["EnableFog"] = bFog;
        if (bFog) {
            fog["Colour"]["R"] = gFogColour.r;
            fog["Colour"]["G"] = gFogColour.g;
            fog["Colour"]["B"] = gFogColour.b;
            fog["Colour"]["A"] = gFogColour.a;

            fog["Min"] = gFogMin;
            fog["Max"] = gFogMax;
        }
    }

    void LoadProps(Track* track, nlohmann::json& data) {
        if (!data.contains("Props") || !data["Props"].is_object()) {
            SPDLOG_INFO("Track is missing props data. Is the scene.json file corrupt?");
            return;
        }

        try {
            track->Props.from_json(data["Props"]);
            track->ResourceName = data["Props"].at("ResourceName").get<std::string>();
        } catch(const std::exception& e) {
            std::cerr << "  Error parsing track properties: " << e.what() << std::endl;
            std::cerr << "    Is your scene.json file out of date?" << std::endl;
        }
    }

    void LoadPaths(Track* track, const std::string& trackPath) {
        const std::string pathFile = trackPath + "/data_paths";
        SPDLOG_INFO("[CustomTrack] Loading paths: {}", pathFile);
        auto res = std::dynamic_pointer_cast<MK64::Paths>(ResourceLoad(pathFile.c_str()));
        if (!res) {
            SPDLOG_ERROR("[CustomTrack] Missing or incompatible path resource: {}", pathFile);
            throw std::runtime_error("Unable to load custom track paths: " + pathFile);
        }
        // Keep waypoint buffers alive even if the resource cache evicts the source.
        u16* sizes = &track->Props.PathSizes.unk0;
        for (int i = 0; i < 5; ++i) {
            track->CustomPathStorage[i].clear();
            track->Props.PathTable2[i] = nullptr;
            sizes[i] = 1;
        }
        for (const auto& obj : res->PathObject) {
            const int32_t index = obj.PathIndex;
            if (index < 0 || index >= 5 || track->Props.PathTable2[index]) continue;
            auto& points = track->CustomPathStorage[index];
            for (const auto& point : obj.PathList) {
                if (point.x == -32768 && point.y == -32768 && point.z == -32768) break;
                points.push_back(point);
            }
            if (points.size() < 2 || points.size() >= 32767) {
                SPDLOG_WARN("[CustomTrack] Invalid waypoint count {} in path {}", points.size(), index);
                points.clear();
                continue;
            }
            points.push_back(TrackPathPoint{static_cast<s16>(-32768), static_cast<s16>(-32768),
                                            static_cast<s16>(-32768), 0});
            sizes[index] = static_cast<u16>(points.size());
            track->Props.PathTable2[index] = points.data();
            SPDLOG_INFO("[CustomTrack] Path {}: {} waypoints", index, points.size() - 1);
        }
        if (!track->Props.PathTable2[0]) {
            SPDLOG_ERROR("[CustomTrack] No valid main path: {}", pathFile);
            throw std::runtime_error("Custom track has no valid main path: " + pathFile);
        }
        if (!track->Props.PathTable2[4]) sizes[4] = 0;
        gVehiclePathSize = sizes[4];
        SPDLOG_INFO("[CustomTrack] Paths loaded: {}", trackPath);
    }

    void LoadTrackInfoData(TrackInfo& info, nlohmann::json& data) {
        if (!data.contains("Props") || !data["Props"].is_object()) {
            SPDLOG_INFO("[SceneManager] [LoadTrackInfoData] Track is missing props data. Is the scene.json file corrupt?");
            return;
        }

        try {
            nlohmann::json& j = data.at("Props");

            info.ResourceName = j.at("ResourceName").get<std::string>();
            info.Name = j.at("Name").get<std::string>();
            info.DebugName = j.at("DebugName").get<std::string>();
            info.Length = j.at("TrackLength").get<std::string>();

            printf("[SceneManager] [LoadTrackInfoData] ResourceName: %s, Name: %s, DebugName: %s, Length: %s\n",
                info.ResourceName.c_str(),
                info.Name.c_str(),
                info.DebugName.c_str(),
                info.Length.c_str()
            );
        } catch(const std::exception& e) {
            std::cerr << "  Error parsing track properties: " << e.what() << std::endl;
            std::cerr << "    Is your scene.json file out of date?" << std::endl;
        }
    }

    void LoadActors(Track* track, nlohmann::json& data) {
        if (!data.contains("Actors") || !data["Actors"].is_array()) {
            SPDLOG_INFO("  This track contains no actors");
            return;
        }

        track->SpawnList.clear(); // Clear existing actors, if any

        for (const auto& actor : data["Actors"]) {
            SpawnParams params;
            params.from_json(actor); //<SpawnParams>();
            if (!params.Name.empty()) {
                track->SpawnList.push_back(params);
            }
        }
    }

    void LoadStaticMeshActors(Track* track, nlohmann::json& data) {
        if (!data.contains("StaticMeshActors") || !data["StaticMeshActors"].is_array()) {
            SPDLOG_INFO("  This track contains no StaticMeshActors!");
            return;
        }

        GetWorld()->StaticMeshActors.clear(); // Clear existing actors, if any
        
        for (const auto& actorJson : data["StaticMeshActors"]) {
            Load_AddStaticMeshActor(actorJson);
        }
    }

    void LoadCustomTrackEffects(Track* track, nlohmann::json& data, const std::string& trackPath) {
        CustomTrack* custom = dynamic_cast<CustomTrack*>(track);
        if (custom == nullptr) {
            return;
        }
        custom->CloudSet.clear();
        custom->bSpawnFinishline = true;
        custom->Rain = false;
        custom->UnderwaterTint = false;
        custom->LapSkyTransition = false;
        custom->RaceScreenTextures = {};
        custom->RainRoofs.clear();
        custom->ScrollMaterials.clear();
        custom->WaterVolumes.clear();
        custom->Objects.Clear();
        bFog = false;
        try {
            LoadFog(data);
        } catch (const std::exception& e) {
            bFog = false;
            SPDLOG_WARN("[CustomTrack] {}: invalid fog parameters: {}", trackPath, e.what());
        }

        try {
            if (data.contains("WaterVolumes")) {
                for (const auto& entry : data.at("WaterVolumes")) {
                    auto bounds = entry.get<std::array<float, 5>>();
                    if (gIsMirrorMode) {
                        const float minX = -bounds[2];
                        bounds[2] = -bounds[1];
                        bounds[1] = minX;
                    }
                    custom->WaterVolumes.push_back({bounds[0], bounds[1], bounds[2], bounds[3], bounds[4]});
                }
            }
            custom->bSpawnFinishline = data.value("SpawnFinishline", true);
            custom->Rain = data.value("Rain", false);
            custom->UnderwaterTint = data.value("UnderwaterTint", false);
            custom->LapSkyTransition = data.value("LapSkyTransition", false);
            custom->RainRoofs = data.value("RainRoofs", std::vector<std::array<float, 9>>{});
            if (data.contains("RaceScreenTextures")) {
                auto textures = data.at("RaceScreenTextures").get<std::array<std::string, 6>>();
                for (auto& texture : textures) {
                    texture = "__OTR__" + trackPath + "/" + texture;
                }
                custom->RaceScreenTextures = std::move(textures);
            }
            auto objects = data.value("AmpedObjects", nlohmann::json::array());
            if (trackPath == "tracks/amped_11" && objects.empty() &&
                ResourceGetDataByName("tracks/amped_11/obj_amped_start_banner") != nullptr) {
                // In the v0.97 pack the banner is centered on waypoint zero, at the origin.
                objects.push_back({{"Model", "amped_start_banner"}, {"Pos", {0, 0, 0}},
                                   {"MirrorModel", true}});
                custom->bSpawnFinishline = false;
            }
            if (!objects.empty()) {
                custom->Objects.Load(objects, trackPath);
            }
            if (data.contains("CloudSet") && data["CloudSet"].is_string()) {
                custom->CloudSet = data["CloudSet"].get<std::string>();
            }
            if (data.contains("ScrollMaterials") && data["ScrollMaterials"].is_array()) {
                for (const auto& entry : data["ScrollMaterials"]) {
                    CustomTrack::ScrollMaterial m;
                    m.Name = entry.at("Material").get<std::string>();
                    m.S = entry.value("S", (int16_t) 0);
                    m.T = entry.value("T", (int16_t) 0);
                    custom->ScrollMaterials.push_back(m);
                }
            }
        } catch (const std::exception& e) {
            SPDLOG_WARN("[CustomTrack] {}: could not read track effects: {}", trackPath, e.what());
        }
    }

    void LoadTour(Track* track, nlohmann::json& data) {
        if (!data.contains("Tour") || !data["Tour"].is_object()) {
            SPDLOG_INFO("  This track does not contain a camera tour");
            return;
        }

        nlohmann::json& tours = data["Tour"];

        // Enable flag
        if (tours.contains("Enabled")) {
            track->bTourEnabled = tours["Enabled"].get<bool>();
        } else {
            track->bTourEnabled = false;
        }

        // Camera shots
        if (tours.contains("Shots") && tours["Shots"].is_array()) {
            track->TourShots.clear();

            for (const auto& shotJson : tours["Shots"]) {
                track->TourShots.push_back(FromJsonCameraShot(shotJson));
            }
        }
    }

    void LoadFog(nlohmann::json& data) {
        if (!data.contains("Fog") || !data["Fog"].is_object()) {
            SPDLOG_INFO("  This track does not contain fog");
            return;
        }

        nlohmann::json& fog = data["Fog"];

        bFog = fog.value("Enabled", false);

        if (!bFog) return;

        // Load color
        if (fog.contains("Colour") && fog["Colour"].is_object()) {
            nlohmann::json& c = fog["Colour"];
            gFogColour.r = c.value("R", 255);
            gFogColour.g = c.value("G", 255);
            gFogColour.b = c.value("B", 255);
            gFogColour.a = c.value("A", 255);
        }

        // Load min/max with safety clamps
        int minVal = fog.value("Min", 0);
        int maxVal = fog.value("Max", 500);

        // Ensure min < max
        if (minVal >= maxVal) {
            minVal = maxVal - 1;
        }

        // Clamp to valid ranges
        minVal = std::clamp(minVal, 0, 999);
        maxVal = std::clamp(maxVal, 1, 1000);

        gFogMin = static_cast<int16_t>(minVal);
        gFogMax = static_cast<int16_t>(maxVal);

    }
}
