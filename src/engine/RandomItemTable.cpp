#include "RandomItemTable.h"
#include "defines.h"
#include "port/Game.h"
#include <algorithm>

extern "C" {
#include "racing/math_util.h"
#include "main.h"
#include "update_objects.h"
#include "racing/actors_extended.h"
}

RandomItemTable::RandomItemTable() {
    mDistanceEnabled = false;
}

bool RandomItemTable::Add(const std::string& resourceName, uint32_t rank, uint32_t weight, float distance) {
    const ItemInfo* info = gItemRegistry.GetInfo(resourceName);
    if (!info) {
        printf("[ItemTables] Failed to add %s to table,\n  item name passed into resourceName does not exist!\n", resourceName.c_str());
        return false;
    }

    if (rank >= mTable.size()) {
        if (rank >= NUM_PLAYERS) {
            printf("[ItemTables] Failed to add item table, rank value too high!\n");
            return false;
        }
        mTable.resize(rank + 1);
    }

    // Check if already exists
    for (const ItemEntry& entry : mTable[rank]) {
        if (entry.Id == info->Id) {
            printf("[ItemTables] %s already exists for this rank, skipping...\n", resourceName.c_str());
            return false;
        }
    }

    mTable[rank].push_back(ItemEntry{info->Id, weight, distance});

    return true;
}

uint8_t RandomItemTable::Roll(uint32_t rank, bool excludeLightning, bool specialItems, uint32_t mode, bool regulate, uint32_t racerCount) const {
    if (rank >= mTable.size()) {
        printf("[ItemTables] [Roll] Invalid rank input %d. Giving player a none item\n", rank);
        return ITEM_NONE;
    }

    // Items that could be selected for this rank
    std::vector<ItemEntry> itemList = mTable.at(rank);
    if (specialItems) {
        uint32_t tripleWeight = 0;
        for (const ItemEntry& entry : itemList) {
            if (entry.Id == ITEM_TRIPLE_GREEN_SHELL && !IsBlacklisted(entry.Id)) {
                tripleWeight = entry.Weight;
                break;
            }
        }
        // Some ranks/modes have no green shell group in the stock table.
        // Fall back to the red group weight so specials remain obtainable.
        if (tripleWeight == 0) {
            for (const ItemEntry& entry : itemList) {
                if (entry.Id == ITEM_TRIPLE_RED_SHELL && !IsBlacklisted(entry.Id)) {
                    tripleWeight = entry.Weight;
                    break;
                }
            }
        }
        if (tripleWeight == 0 && !itemList.empty()) tripleWeight = 5;
        if (tripleWeight > 0) {
            for (const uint32_t id : { (uint32_t)ITEM_GREEN_SHELL_SCATTER,
                    (uint32_t)ITEM_GREEN_SHELL_BURST, (uint32_t)ITEM_GIANT_BANANA,
                    (uint32_t)ITEM_GIANT_GREEN_SHELL, (uint32_t)ITEM_KAMEHAMEHA, (uint32_t)ITEM_BONUS_BOMB }) {
                // The new beam uses race tumble physics, not battle balloons.
                if ((id == ITEM_KAMEHAMEHA || id == ITEM_BONUS_BOMB) && gModeSelection == BATTLE) continue;
                bool present = false;
                for (const auto& entry : itemList) if (entry.Id == id) present = true;
                if (!present) itemList.push_back(ItemEntry{id, tripleWeight, 0.0f});
            }
        }
    }
    if (specialItems && gModeSelection != BATTLE) {
        uint32_t blueWeight = 0;
        bool present = false;
        for (const auto& entry : itemList) {
            if (entry.Id == ITEM_BLUE_SPINY_SHELL && !IsBlacklisted(entry.Id))
                blueWeight += entry.Weight;
            if (entry.Id == ITEM_BONUS_TRAIN) present = true;
        }
        if (blueWeight && !present)
            itemList.push_back(ItemEntry{(uint32_t)ITEM_BONUS_TRAIN, blueWeight, 0.0f});
    }
    if (specialItems && gModeSelection != BATTLE && !excludeLightning) {
        uint32_t thunderWeight = 0;
        bool present = false;
        for (const auto& entry : itemList) {
            if (entry.Id == ITEM_THUNDERBOLT && !IsBlacklisted(entry.Id))
                thunderWeight += entry.Weight;
            if (entry.Id == ITEM_BONUS_THWOMP) present = true;
        }
        if (thunderWeight && !present)
            itemList.push_back(ItemEntry{(uint32_t)ITEM_BONUS_THWOMP, thunderWeight, 0.0f});
    }
    // Chaos makes every registered native bonus equiprobable, regardless of rank.
    // Keep the battle restrictions and the custom-item ruleset intact.
    if (mode == 3 && gModeSelection != BATTLE) {
        itemList.clear();
        for (uint32_t id = ITEM_BANANA; id < ITEM_MAX; ++id) {
            if (!specialItems && (id == ITEM_GREEN_SHELL_SCATTER || id == ITEM_GREEN_SHELL_BURST ||
                id == ITEM_GIANT_BANANA || id == ITEM_GIANT_GREEN_SHELL || id == ITEM_KAMEHAMEHA ||
                id == ITEM_BONUS_TRAIN || id == ITEM_BONUS_THWOMP || id == ITEM_BONUS_BOMB)) continue;
            itemList.push_back(ItemEntry{id, 100, 0.0f});
        }
    }
    // Normalize after applying the user's weight multipliers and the population
    // adjustment. Scale ordinary weights first to keep small chances nonzero.
    for (auto& entry : itemList) {
        if (mode != 0) entry.Weight *= 100;
        if (mode == 4) {
            const std::string key = "gItemWeight." + std::to_string(entry.Id);
            entry.Weight = entry.Weight * std::clamp(CVarGetInteger(key.c_str(), 100), 0, 300) / 100;
        }
        if (regulate && (entry.Id == ITEM_THUNDERBOLT || entry.Id == ITEM_BONUS_THWOMP))
            entry.Weight = entry.Weight * 8 / std::max<uint32_t>(8, racerCount);
        if (regulate && BonusDistribution_Blocked(entry.Id)) entry.Weight = 0;
    }
    if (itemList.empty()) {
        printf("[ItemTables] [Roll] itemList empty. Giving player a none item\n");
        return ITEM_NONE;
    }

    // Calculate total weight
    uint32_t totalWeight = 0;
    for (const ItemEntry& entry : itemList) {
        if (!ItemSelection_IsEnabled(entry.Id) || this->IsBlacklisted(entry.Id) || (excludeLightning && (entry.Id == ITEM_THUNDERBOLT || entry.Id == ITEM_BONUS_THWOMP))) {
            continue;
        }
        totalWeight += entry.Weight;
    }

    // Avoid division by zero
    if (totalWeight == 0) {
        printf("[ItemTables] [Roll] No items to give out for this rank. Giving player a none item\n");
        return ITEM_NONE;
    }

    // Pick a random number from zero to (totalWeight - 1)
    uint32_t rand = (uint32_t)(((uint64_t)random_u16() * totalWeight) >> 16);

    // Cumulative sum over weights
    uint32_t accumulated = 0;
    for (const ItemEntry& entry : itemList) {
        if (!ItemSelection_IsEnabled(entry.Id) || this->IsBlacklisted(entry.Id) || (excludeLightning && (entry.Id == ITEM_THUNDERBOLT || entry.Id == ITEM_BONUS_THWOMP))) {
            continue;
        }
        accumulated += entry.Weight;
        if (rand < accumulated) {
            return static_cast<uint8_t>(entry.Id);
        }
    }

    // Fallback (should not happen)
    printf("[ItemTables] [Roll] Reached unreachable code\n");
    [[unlikely]] return ITEM_NONE;
}

void RandomItemTable::Blacklist(const std::string& resourceName) {
    const ItemInfo* info = gItemRegistry.GetInfo(resourceName);
    if (!info) {
        return;
    }

    mBlacklist.insert(info->Id);
}

bool RandomItemTable::IsBlacklisted(uint32_t itemId) const {
    //return mBlacklist.contains(itemId);
    return mBlacklist.find(itemId) != mBlacklist.end();
}

void RandomItemTable::ClearBlacklist() {
    mBlacklist.clear();
}
