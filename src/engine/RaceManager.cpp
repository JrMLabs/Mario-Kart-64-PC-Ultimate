#include "port/LocalMultiplayer.h"
#include "RaceManager.h"
#include <algorithm>

#include "AllActors.h"
#include "World.h"
#include "port/Game.h"
#include "engine/editor/Editor.h"
#include "engine/editor/SceneManager.h"
#include "engine/RandomItemTable.h"

extern "C" {
#include "racing/render_courses.h"
#include "racing/math_util.h"
#include "racing/actors.h"
#include "racing/actors_extended.h"
#include "main.h"
#include "effects.h"
}

RaceManager::RaceManager(World& world) : WorldContext(world) {
}

std::unordered_map<uintptr_t, std::shared_ptr<Vtx>> mirroredVtxCache;

// Populates a collision mesh for mirror mode
extern "C" void add_triangle_to_collision_mesh(Vtx* vtx1, Vtx* vtx2, Vtx* vtx3, Vtx** outVtx1, Vtx** outVtx2, Vtx** outVtx3) {
    if (gIsMirrorMode != 0) {
        auto getOrCreateMirrored = [](Vtx* original) -> Vtx* {
            uintptr_t key = reinterpret_cast<uintptr_t>(original);
            
            auto it = mirroredVtxCache.find(key);
            if (it != mirroredVtxCache.end()) {
                return it->second.get();
            }

            auto newVtx = std::make_shared<Vtx>(*original);
            newVtx->v.ob[0] = -newVtx->v.ob[0];

            mirroredVtxCache[key] = newVtx;

            return newVtx.get();
        };

        Vtx* m1 = getOrCreateMirrored(vtx1);
        Vtx* m2 = getOrCreateMirrored(vtx2);
        Vtx* m3 = getOrCreateMirrored(vtx3);

        // don't invert winding here, already done in the gfx
        *outVtx1 = m1;
        *outVtx2 = m2;
        *outVtx3 = m3;

    } else {
        // Pas de miroir, on passe les originaux
        *outVtx1 = vtx1;
        *outVtx2 = vtx2;
        *outVtx3 = vtx3;
    }
}

void RaceManager::Load() {
    auto* track = GetWorld()->GetTrack();
    if (track) {
        mirroredVtxCache.clear();
        track->Load();
    } else {
        printf("[RaceManager] [Load] Track was nullptr\n");
    }
}

static float sNextGlobalAward = 0.0f;
static float sNextGlobalUse = 0.0f;
static float sNextBlueAward = 0.0f;
static float sNextTrainAward = 0.0f;

void RaceManager::PreInit() {
    sNextGlobalAward = sNextBlueAward = sNextTrainAward = sNextGlobalUse = 0.0f;
    // Ruleset options
    if (CVarGetInteger("gDisableItemboxes", false) == true) {
        gPlaceItemBoxes = false;
    } else {
        gPlaceItemBoxes = true;
    }

    RaceManager::SetItemTables();
}

void RaceManager::BeginPlay() {
    auto track = WorldContext.GetTrack();

    if (track) {
        // Do not spawn finishline in credits or battle mode. And if bSpawnFinishline.
        if ((gGamestate != CREDITS_SEQUENCE) && (gModeSelection != BATTLE)) {
            if (track->bSpawnFinishline) {
                if (track->FinishlineSpawnPoint.has_value()) {
                    AFinishline* finishline = AFinishline::Spawn(track->FinishlineSpawnPoint.value(), IRotator(0, 0, 0));
                    finishline->bIsFinishline = true;
                } else {
                    AFinishline* finishline = AFinishline::Spawn();
                    finishline->bIsFinishline = true;
                }
            }
        }
        gEditor.AddLight("Sun", nullptr, D_800DC610[1].l->l.dir);

        track->BeginPlay();
    }
}

void RaceManager::PostInit() {
    // Ruleset options
    if (CVarGetInteger("gAllThwompsAreMarty", false) == true) {
        for (auto& object : GetWorld()->Objects) {
            if (OThwomp* thwomp = dynamic_cast<OThwomp*>(object.get())) {
                gObjectList[thwomp->_objectIndex].unk_0D5 = OThwomp::States::JAILED; // Sets all the thwomp behaviour flags to marty
                thwomp->Behaviour = OThwomp::States::JAILED;
            }
        }
    }

    if (CVarGetInteger("gAllBombKartsChase", false) == true) {
        for (auto& object : GetWorld()->Objects) {
            if (OBombKart* kart = dynamic_cast<OBombKart*>(object.get())) {
                kart->Behaviour = OBombKart::States::CHASE;
            }
        }
    }

    if (CVarGetInteger("gGoFish", false) == true) {
        OTrophy::Spawn(FVector(0,0,0), OTrophy::TrophyType::GOLD, OTrophy::Behaviour::GO_FISH);
    }
}

void RaceManager::SetItemTables() {
    std::optional<std::string> humanTableName;
    std::optional<std::string> cpuTableName;

    switch(gModeSelection) {
        case GRAND_PRIX:
            if (CVarGetInteger("gHarderCPU", false) == true) {
                humanTableName = "mk:hard_cpu_grand_prix";
                cpuTableName = "mk:hard_cpu_grand_prix";
            } else { // normal gameplay
                humanTableName = "mk:human_grand_prix";
                cpuTableName = "mk:cpu_grand_prix";
            }
            break;
        case VERSUS:
            switch (gPlayerCountSelection1) {
                case TWO_PLAYERS_SELECTED:
                    humanTableName = "mk:versus_2p";
                    cpuTableName = "mk:versus_2p"; // Required for demo mode to work
                    break;
                case THREE_PLAYERS_SELECTED:
                    humanTableName = "mk:versus_3p";
                    cpuTableName = "mk:versus_3p";
                    break;
                case FOUR_PLAYERS_SELECTED:
                    humanTableName = "mk:versus_4p";
                    cpuTableName = "mk:versus_4p";
                    break;
            }
            break;
        case BATTLE:
            humanTableName = "mk:battle";
            break;
    }
    if (LocalMP_IsActive() && gModeSelection != BATTLE) {
        const bool bots = LocalMP_RacerCount() > LocalMP_Count();
        humanTableName = bots && CVarGetInteger("gHarderCPU", false) ?
                         "mk:hard_cpu_grand_prix" : "mk:human_grand_prix";
        if (bots) {
            cpuTableName = CVarGetInteger("gHarderCPU", false) ? "mk:hard_cpu_grand_prix" : "mk:cpu_grand_prix";
        } else {
            cpuTableName.reset();
        }
    }
    if (humanTableName.has_value()) {
        mHumanItemTable = gItemTableRegistry.Get(humanTableName.value());
    } else {
        mHumanItemTable = nullptr;
    }
    if (cpuTableName.has_value()) {
        mCPUItemTable = gItemTableRegistry.Get(cpuTableName.value());
    } else {
        mCPUItemTable = nullptr;
    }
    printf("[RaceManager] Selected human item probability table %s\n", humanTableName.value_or("none").c_str());
    printf("[RaceManager] Selected cpu item probability table %s\n", cpuTableName.value_or("none").c_str());
}

static uint32_t DistributionMode() {
    return gModeSelection == BATTLE ? 0u :
        static_cast<uint32_t>(std::clamp(CVarGetInteger("gItemDistribution.Mode", 1), 0, 4));
}

extern "C" bool BonusDistribution_RegulationEnabled(void) {
    return DistributionMode() != 0 && CVarGetInteger("gItemDistribution.Regulate", 1) != 0;
}
extern "C" bool BonusDistribution_GlobalUseReady(void) {
    return !BonusDistribution_RegulationEnabled() || gCourseTimer >= sNextGlobalUse;
}
extern "C" void BonusDistribution_RecordGlobalUse(void) {
    if (BonusDistribution_RegulationEnabled()) sNextGlobalUse = gCourseTimer + 12.0f;
}
extern "C" bool BonusDistribution_AwardCoolingDown(s32 item) {
    if (item == ITEM_THUNDERBOLT || item == ITEM_BONUS_THWOMP)
        return gCourseTimer < sNextGlobalAward;
    if (item == ITEM_BLUE_SPINY_SHELL) return gCourseTimer < sNextBlueAward;
    if (item == ITEM_BONUS_TRAIN) return gCourseTimer < sNextTrainAward;
    return false;
}

static int16_t RollRaceItem(const RandomItemTable& table, uint32_t rank, bool specialItems = false) {
    const uint32_t mode = DistributionMode();
    const uint32_t count = std::max(1, LocalMP_RacerCount());
    const uint32_t rows = table.RankCount();
    if (rows == 0) return ITEM_NONE;
    rank = std::min(rank, count - 1);
    if (mode == 0) {
        if (LocalMP_IsActive() && count > NUM_PLAYERS)
            rank = std::min<uint32_t>(NUM_PLAYERS - 1, rank * NUM_PLAYERS / count);
        const auto item = table.Roll(rank, false, specialItems);
        if (MultiplayerOptions_SixteenEnabled() && (item == ITEM_THUNDERBOLT || item == ITEM_BONUS_THWOMP) && random_u16() < 0xC000)
            return table.Roll(rank, true, specialItems);
        return item;
    }
    // Sample the two adjacent normalized distributions. This is equivalent
    // to linear interpolation of probabilities, including after filtering.
    double position = count > 1 ? double(rank) * (rows - 1) / (count - 1) : 0.0;
    if (mode == 2) position = (position + (rows - 1) * 0.5) * 0.5;
    uint32_t row = static_cast<uint32_t>(position);
    if (row + 1 < rows && random_u16() < (position - row) * 65536.0) ++row;
    const bool regulate = BonusDistribution_RegulationEnabled();
    auto item = table.Roll(row, false, specialItems, mode, regulate, count);
    if (regulate) {
        if (item == ITEM_THUNDERBOLT || item == ITEM_BONUS_THWOMP)
            sNextGlobalAward = gCourseTimer + 12.0f;
        else if (item == ITEM_BLUE_SPINY_SHELL) sNextBlueAward = gCourseTimer + 3.0f;
        else if (item == ITEM_BONUS_TRAIN) sNextTrainAward = gCourseTimer + 3.0f;
    }
    return item;
}

extern "C" int16_t RaceManager_GetRandomHumanItem(uint32_t rank) {
    auto* table = GetWorld()->GetRaceManager().GetHumanItemTable();
    return table ? RollRaceItem(*table, rank, ItemRules_Active()) : ITEM_NONE;
}

extern "C" int16_t RaceManager_GetRandomCPUItem(uint32_t rank) {
    auto& raceManager = GetWorld()->GetRaceManager();
    const bool shared = DistributionMode() != 0;
    auto* table = shared ? raceManager.GetHumanItemTable() : raceManager.GetCPUItemTable();
    return table ? RollRaceItem(*table, rank, shared && ItemRules_Active()) : ITEM_NONE;
}
