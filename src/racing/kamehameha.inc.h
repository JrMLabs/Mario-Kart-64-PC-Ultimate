/* Straight, steerable energy beam for the local human item inventory. */
#include <libultra/gbi.h>
#include <main.h>
#include <math.h>
#include <string.h>
#include "kamehameha_mesh.h"
#include "port/audio/HMAS.h"

#define KAME_CHARGE_TICKS 30
#define KAME_FIRE_TICKS 36
// Decoded MP3 lengths: 6.19975 s and 5.70244 s, at 60 simulation ticks/s.
#define KAME_AUDIO_CHARGE_TICKS 372
#define KAME_AUDIO_FIRE_TICKS 342
#define KAME_RANGE 600.0f
#define KAME_RADIUS 24.0f
typedef struct {
    s16 phase; // idle, charging, firing
    s16 ticks;
    s16 duration;
    s16 heading;
    Vec3f origin;
    f32 reach;
    bool hit[NUM_RACERS];
} KameState;
static KameState sKame[MAX_HUMAN_PLAYERS];

static s16 kame_audio(s32 playerId, bool firing) {
    if (KameAudio_Play(playerId, firing))
        return firing ? KAME_AUDIO_FIRE_TICKS : KAME_AUDIO_CHARGE_TICKS;
    func_800C9060(playerId, firing ? SOUND_ACTION_EXPLOSION :
        SOUND_ARG_LOAD(0x19, 0x00, 0x80, 0x12));
    return firing ? KAME_FIRE_TICKS : KAME_CHARGE_TICKS;
}

static void kame_pose(KameState* state, Player* player) {
    state->heading = player->rotation[1] + player->unk_0C0;
    Vec3f offset = {0.0f, 0.0f, player->boundingBoxSize + 9.0f};
    func_802B64C4(offset, state->heading);
    state->origin[0] = player->pos[0] + offset[0];
    state->origin[1] = player->pos[1] + 4.0f;
    state->origin[2] = player->pos[2] + offset[2];
}

static void start_kamehameha(Player* player) {
    s32 id = player - gPlayerOne;
    if (id < 0 || id >= MAX_HUMAN_PLAYERS || !ItemRules_Active() || sKame[id].phase) return;
    KameState* state = &sKame[id];
    memset(state, 0, sizeof(*state));
    state->phase = 1;
    state->ticks = state->duration = kame_audio(id, false);
    kame_pose(state, player);
}

static bool kame_blocked(struct Collision* collision, const f32* from, const f32* to) {
    actor_terrain_collision(collision, 2.0f, to[0], to[1], to[2], from[0], from[1], from[2]);
    return collision->surfaceDistance[0] < 0.0f || collision->surfaceDistance[1] < 0.0f ||
           collision->surfaceDistance[2] < -2.0f;
}

static void kame_apply_beam(KameState* state, Player* player, s32 id) {
    Vec3f forward = {0.0f, 0.0f, 1.0f};
    func_802B64C4(forward, state->heading);
    struct Collision collision = player->collision;
    Vec3f prev = { player->pos[0], state->origin[1], player->pos[2] };
    state->reach = 0.0f;
    if (kame_blocked(&collision, prev, state->origin)) return;
    vec3f_copy_return(prev, state->origin);
    for (f32 d = 10.0f; d <= KAME_RANGE; d += 10.0f) {
        Vec3f next = {state->origin[0] + forward[0]*d, state->origin[1],
                      state->origin[2] + forward[2]*d};
        if (kame_blocked(&collision, prev, next)) break;
        state->reach = d;
        vec3f_copy_return(prev, next);
    }
    const s32 count = MIN(NUM_RACERS, LocalMP_RacerCount());
    for (s32 i = 0; i < count; ++i) {
        Player* target = &gPlayers[i];
        if (i == id || state->hit[i] || !(target->type & PLAYER_EXISTS) ||
            (target->type & (PLAYER_CINEMATIC_MODE | PLAYER_INVISIBLE_OR_BOMB)) ||
            (target->effects & (STAR_EFFECT | BOO_EFFECT)) ||
            (target->lakituProps & (HELD_BY_LAKITU | LAKITU_SCENE))) continue;
        const f32 dx = target->pos[0] - state->origin[0];
        const f32 dy = target->pos[1] - state->origin[1];
        const f32 dz = target->pos[2] - state->origin[2];
        const f32 along = dx*forward[0] + dz*forward[2];
        if (along < 0.0f || along > state->reach || state->reach <= 0.0f) continue;
        const f32 lateralX = dx - along*forward[0];
        const f32 lateralZ = dz - along*forward[2];
        const f32 radius = KAME_RADIUS + target->boundingBoxSize;
        if (lateralX*lateralX + dy*dy + lateralZ*lateralZ > radius*radius) continue;
        // Test a short lateral path too, so nearby walls shield racers.
        Vec3f center = {state->origin[0] + along*forward[0], state->origin[1],
                         state->origin[2] + along*forward[2]};
        struct Collision side = target->collision;
        if (kame_blocked(&side, center, target->pos)) continue;
        state->hit[i] = true;
        // Direct full physics impact, including off-screen CPUs and racers
        // already airborne. No per-frame stun lock on the same opponent.
        target->triggers &= ~(HIGH_TUMBLE_TRIGGER | LOW_TUMBLE_TRIGGER | VERTICAL_TUMBLE_TRIGGER);
        trigger_high_tumble(target, (s8)i);
        target->kartHopVelocity = 15.0f;
        target->velocity[0] += forward[0] * 12.0f;
        target->velocity[2] += forward[2] * 12.0f;
    }
}

static bool update_kamehameha(Player* player) {
    const s32 id = player - gPlayerOne;
    if (id < 0 || id >= MAX_HUMAN_PLAYERS) return false;
    KameState* state = &sKame[id];
    if (!state->phase) return false;
    if (!ItemRules_Active() || player->currentItemCopy != ITEM_KAMEHAMEHA ||
        !(player->type & PLAYER_HUMAN) || prevent_item_use(player)) {
        KameAudio_Stop(id);
        memset(state, 0, sizeof(*state));
        return false;
    }
    kame_pose(state, player); // update both the origin and aim every tick
    if (state->phase == 1) {
        if (--state->ticks > 0) return true;
        state->phase = 2;
        state->ticks = state->duration = kame_audio(id, true);
    }
    kame_apply_beam(state, player, id);
    if (--state->ticks <= 0) {
        KameAudio_Stop(id);
        memset(state, 0, sizeof(*state));
        ItemUse_Consume(id);
    }
    return true;
}

void Kamehameha_Render(void) {
    if (!ItemRules_Active()) return;
    for (s32 i = 0; i < MAX_HUMAN_PLAYERS; ++i) {
        KameState* state = &sKame[i];
        if (!state->phase || (state->phase == 2 && state->reach <= 0.0f)) continue;
        Mat4 matrix;
        Vec3s rotation = {0, (s16)-state->heading, 0};
        mtxf_pos_rotation_xyz(matrix, state->origin, rotation);
        const f32 scale = state->phase == 1 ?
            0.035f + 0.13f * (state->duration - state->ticks) / MAX(1, state->duration) :
            KAME_RADIUS / 100.0f;
        for (s32 j = 0; j < 3; ++j) {
            matrix[0][j] *= scale;
            matrix[1][j] *= scale;
            matrix[2][j] *= state->phase == 1 ? scale : state->reach / 100.0f;
        }
        if (!render_set_position(matrix, 0)) continue;
        gDPPipeSync(gDisplayListHead++);
        gSPTexture(gDisplayListHead++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF);
        gSPSetGeometryMode(gDisplayListHead++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
        gSPClearGeometryMode(gDisplayListHead++, G_LIGHTING | G_CULL_BACK | G_CULL_FRONT);
        gDPSetCombineMode(gDisplayListHead++, G_CC_SHADE, G_CC_SHADE);
        gDPSetOtherMode(gDisplayListHead++,
            G_AD_NOTPATTERN | G_CD_MAGICSQ | G_CK_NONE | G_TC_FILT | G_TF_BILERP | G_TT_NONE |
            G_TL_TILE | G_TD_CLAMP | G_TP_PERSP | G_CYC_1CYCLE | G_PM_NPRIMITIVE,
            G_AC_NONE | G_ZS_PIXEL | G_RM_AA_ZB_OPA_SURF | G_RM_AA_ZB_OPA_SURF2);
        if (state->phase == 1) drawKameChargeOrb();
        else {
            drawKameCore();
            gDPPipeSync(gDisplayListHead++);
            gDPSetRenderMode(gDisplayListHead++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
            drawKameOuter();
        }
        gDPPipeSync(gDisplayListHead++);
        gDPSetRenderMode(gDisplayListHead++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
        gSPSetGeometryMode(gDisplayListHead++, G_CULL_BACK);
        gSPTexture(gDisplayListHead++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
        gDPSetCombineMode(gDisplayListHead++, G_CC_MODULATEIA, G_CC_MODULATEIA);
    }
}
