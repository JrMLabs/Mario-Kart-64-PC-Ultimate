#pragma once

#ifdef __cplusplus
namespace ExtraRacers {
void Load();
void DrawPicker();
}

extern "C" {
#endif

void ExtraRacers_BeginRace(int enabled);
int ExtraRacers_BaseCharacter(int player, int normalCharacter);
const char* ExtraRacers_KartAsset(int player, const char* original);

#ifdef __cplusplus
}
#endif
