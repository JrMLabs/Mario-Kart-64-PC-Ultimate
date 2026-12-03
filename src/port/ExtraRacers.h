#pragma once

#include <stddef.h>

#ifdef __cplusplus
namespace ExtraRacers {
void Load();
void DrawCharacterSelect(bool visible);
}

extern "C" {
#endif

struct CtlEntry;
struct SequenceChannel;
int ExtraRacers_TakeCharacterPick(int player);
void ExtraRacers_ClearCharacterPick(int player);
void ExtraRacers_BeginRace(int enabled);
int ExtraRacers_SpawnCharacter(int player, int normalCharacter, int playerType);
const char* ExtraRacers_KartFrame(int player, const char* original);
const char* ExtraRacers_KartPalette(int player, const char* original, size_t size);
const char* ExtraRacers_Name(int player, const char* original);
void ExtraRacers_SetVoiceChannel(int channel, int player);
struct CtlEntry* ExtraRacers_VoiceBank(const struct SequenceChannel* channel);

#ifdef __cplusplus
}
#endif
