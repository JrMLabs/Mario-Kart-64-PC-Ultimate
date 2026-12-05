#pragma once

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
namespace ExtraRacers {
void Load();
void DrawCharacterSelect(bool visible);
}

extern "C" {
#endif

struct Instrument;
struct SequenceChannel;
int ExtraRacers_TakeCharacterPick(int player);
void ExtraRacers_ClearCharacterPick(int player);
void ExtraRacers_BeginRace(int enabled);
int ExtraRacers_SpawnCharacter(int player, int normalCharacter, int playerType);
const char* ExtraRacers_KartFrame(int player, const char* original);
const char* ExtraRacers_KartPalette(int player, const char* original, size_t size);
const char* ExtraRacers_Name(int player, const char* original);
bool ExtraRacers_HasVoice(int player);
unsigned int ExtraRacers_ResolveVoice(int player, int soundId);
void ExtraRacers_ApplyVoiceCommand(int channel, unsigned int command);
struct Instrument* ExtraRacers_VoiceInstrument(const struct SequenceChannel* channel, int nativeProgram);

#ifdef __cplusplus
}
#endif
