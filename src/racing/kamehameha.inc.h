/* Steerable energy beam: straight in plan, following the local road height. */
#include <libultra/gbi.h>
#include <main.h>
#include <math.h>
#include <string.h>
#include "kamehameha_mesh.h"
#include "port/audio/HMAS.h"

#define KAME_CHARGE_TICKS 10
#define KAME_FIRE_TICKS 36
// Switch from the charge sound to the full firing sound when the beam begins.
#define KAME_AUDIO_CHARGE_TICKS 120
#define KAME_AUDIO_FIRE_TICKS 342
#define KAME_MAX_RANGE 3000
#define KAME_RADIUS 10.0f
#define KAME_STEP 10
#define KAME_STEPS (KAME_MAX_RANGE / KAME_STEP)
#define KAME_VERTICAL_RADIUS 15.0f
#define KAME_MAX_HEIGHT_STEP 18.0f
#define KAME_MAX_GROUND_GAP_STEPS 3
typedef struct {
    s16 phase; // idle, charging, firing
    s16 ticks;
    s16 duration;
    s16 heading;
    Vec3f origin;
    f32 reach;
    s32 rangeSteps;
    f32 widthScale;
    f32 height[KAME_STEPS + 1];
    bool inContact[NUM_RACERS]; // rearm when a racer leaves the beam
} KameState;
static KameState sKame[NUM_RACERS];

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
    if (id < 0 || id >= NUM_RACERS || !ItemRules_Active() || sKame[id].phase) return;
    KameState* state = &sKame[id];
    memset(state, 0, sizeof(*state));
    state->phase = 1;
    const s32 chargeTicks = kame_audio(id, false);
    state->ticks = state->duration = MAX(1, chargeTicks * bonus_option(BONUS_CFG_KAME_CHARGE) / 100);
    state->rangeSteps = bonus_option(BONUS_CFG_KAME_RANGE) / KAME_STEP;
    state->widthScale = bonus_option(BONUS_CFG_KAME_WIDTH) / 100.0f;
    kame_pose(state, player);
}

// Query the nearby floor, never snap to a distant bridge or another level.
static bool kame_ground(struct Collision* probe, f32 x, f32 z, f32 previous, f32* ground) {
    const f32 y = previous + KAME_MAX_HEIGHT_STEP + 3.0f;
    check_bounding_collision(probe, 2.0f, x, y, z);
    if (!probe->unk34 || probe->orientationVector[1] < 0.45f) return false;
    const f32 h = calculate_surface_height(x, y, z, probe->meshIndexZX);
    if (!isfinite(h) || fabsf(h - previous) > KAME_MAX_HEIGHT_STEP) return false;
    *ground = h;
    return true;
}

static bool kame_wall_blocked(struct Collision* collision, const f32* from, const f32* to) {
    actor_terrain_collision(collision, 2.0f, to[0], to[1], to[2], from[0], from[1], from[2]);
    return collision->surfaceDistance[0] < 0.0f || collision->surfaceDistance[1] < 0.0f;
}

static f32 kame_height_at(const KameState* state, f32 distance) {
    const s32 last = (s32)(state->reach / KAME_STEP);
    const s32 i = MIN(last, (s32)(distance / KAME_STEP));
    if (i >= last) return state->height[last];
    const f32 fraction = (distance - i * KAME_STEP) / KAME_STEP;
    return state->height[i] + (state->height[i+1] - state->height[i]) * fraction;
}

static void kame_apply_beam(KameState* state, Player* player, s32 id) {
    Vec3f forward = {0.0f, 0.0f, 1.0f};
    func_802B64C4(forward, state->heading);
    struct Collision probe = player->collision;
    struct Collision wall = player->collision;
    const f32 estimatedGround = player->pos[1] - player->boundingBoxSize;
    f32 ground = estimatedGround;
    kame_ground(&probe, player->pos[0], player->pos[2], estimatedGround, &ground);
    const f32 clearance = MAX(5.0f, player->boundingBoxSize + 1.0f);
    f32 nextGround = ground;
    state->reach = 0.0f;
    kame_ground(&probe, state->origin[0], state->origin[2], ground, &nextGround);
    Vec3f prev = { player->pos[0], ground + clearance, player->pos[2] };
    state->origin[1] = nextGround + clearance;
    if (kame_wall_blocked(&wall, prev, state->origin)) {
        memset(state->inContact, 0, sizeof(state->inContact));
        return;
    }
    ground = nextGround;
    state->height[0] = state->origin[1];
    vec3f_copy_return(prev, state->origin);
    s32 gapSteps = 0;
    for (s32 step = 1; step <= state->rangeSteps; ++step) {
        const f32 d = step * KAME_STEP;
        Vec3f next = {state->origin[0] + forward[0]*d, 0.0f,
                      state->origin[2] + forward[2]*d};
        // Allow small gaps between floor samples, but only extend the hit
        // area past them once the beam finds the floor again.
        nextGround = ground;
        const bool onFloor = kame_ground(&probe, next[0], next[2], ground, &nextGround);
        gapSteps = onFloor ? 0 : gapSteps + 1;
        if (gapSteps > KAME_MAX_GROUND_GAP_STEPS) break;
        next[1] = nextGround + clearance;
        if (kame_wall_blocked(&wall, prev, next)) break;
        ground = nextGround;
        state->height[step] = next[1];
        if (onFloor) state->reach = d;
        vec3f_copy_return(prev, next);
    }
    const s32 count = MIN(NUM_RACERS, LocalMP_RacerCount());
    for (s32 i = 0; i < count; ++i) {
        Player* target = &gPlayers[i];
        const bool wasInContact = state->inContact[i];
        // Every miss (including a wall or loss of eligibility) rearms this racer.
        state->inContact[i] = false;
        if (i == id || !(target->type & PLAYER_EXISTS) ||
            (target->type & (PLAYER_CINEMATIC_MODE | PLAYER_INVISIBLE_OR_BOMB)) ||
            (target->effects & (STAR_EFFECT | BOO_EFFECT)) ||
            (target->lakituProps & (HELD_BY_LAKITU | LAKITU_SCENE))) continue;
        const f32 dx = target->pos[0] - state->origin[0];
        const f32 dz = target->pos[2] - state->origin[2];
        const f32 along = dx*forward[0] + dz*forward[2];
        if (along < 0.0f || along > state->reach || state->reach <= 0.0f) continue;
        const f32 lateralX = dx - along*forward[0];
        const f32 lateralZ = dz - along*forward[2];
        const f32 radius = KAME_RADIUS * state->widthScale + target->boundingBoxSize;
        const f32 dy = target->pos[1] - kame_height_at(state, along);
        const f32 vertical = KAME_VERTICAL_RADIUS * state->widthScale + target->boundingBoxSize;
        if ((lateralX*lateralX + lateralZ*lateralZ)/(radius*radius) +
            dy*dy/(vertical*vertical) > 1.0f) continue;
        // Test a short lateral path too, so nearby walls shield racers.
        Vec3f center = {state->origin[0] + along*forward[0], kame_height_at(state, along),
                         state->origin[2] + along*forward[2]};
        struct Collision side = target->collision;
        if (kame_wall_blocked(&side, center, target->pos)) continue;
        state->inContact[i] = true;
        if (!wasInContact) {
            bonus_scaled_impact(target, (s8)i, forward[0], forward[2],
                                bonus_option(BONUS_CFG_KAME_IMPACT) / 100.0f);
        }
    }
}

static bool update_kamehameha(Player* player) {
    const s32 id = player - gPlayerOne;
    if (id < 0 || id >= NUM_RACERS) return false;
    KameState* state = &sKame[id];
    if (!state->phase) return false;
    if (!ItemRules_Active() || player->currentItemCopy != ITEM_KAMEHAMEHA ||
        !(player->type & PLAYER_EXISTS) || (player->type & PLAYER_CINEMATIC_MODE) || prevent_item_use(player)) {
        KameAudio_Stop(id);
        memset(state, 0, sizeof(*state));
        if (!(player->type & PLAYER_HUMAN)) player->currentItemCopy = ITEM_NONE;
        return false;
    }
    kame_pose(state, player); // update both the origin and aim every tick
    if (state->phase == 1) {
        if (--state->ticks > 0) return true;
        state->phase = 2;
        const s32 fireTicks = kame_audio(id, true);
        state->ticks = state->duration = MAX(1, fireTicks * bonus_option(BONUS_CFG_KAME_DURATION) / 100);
    }
    kame_apply_beam(state, player, id);
    if (--state->ticks <= 0) {
        KameAudio_Stop(id);
        memset(state, 0, sizeof(*state));
        if (player->type & PLAYER_HUMAN) ItemUse_Consume(id);
        else player->currentItemCopy = ITEM_NONE;
    }
    return true;
}

static void kame_render_setup(void) {
    gDPPipeSync(gDisplayListHead++);
    gSPTexture(gDisplayListHead++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF);
    gSPSetGeometryMode(gDisplayListHead++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gSPClearGeometryMode(gDisplayListHead++, G_LIGHTING | G_CULL_BACK | G_CULL_FRONT);
    gDPSetCombineMode(gDisplayListHead++, G_CC_SHADE, G_CC_SHADE);
    gDPSetOtherMode(gDisplayListHead++,
        G_AD_NOTPATTERN | G_CD_MAGICSQ | G_CK_NONE | G_TC_FILT | G_TF_BILERP | G_TT_NONE |
        G_TL_TILE | G_TD_CLAMP | G_TP_PERSP | G_CYC_1CYCLE | G_PM_NPRIMITIVE,
        G_AC_NONE | G_ZS_PIXEL | G_RM_AA_ZB_OPA_SURF | G_RM_AA_ZB_OPA_SURF2);
}

static bool kame_render_piece(Vec3f origin, s16 yaw, s16 pitch, f32 radiusScale, f32 lengthScale, bool orb) {
    Mat4 matrix;
    Vec3s rotation = {pitch, yaw, 0};
    mtxf_pos_rotation_xyz(matrix, origin, rotation);
    for (s32 j = 0; j < 3; ++j) {
        matrix[0][j] *= radiusScale;
        matrix[1][j] *= radiusScale;
        matrix[2][j] *= lengthScale;
    }
    if (!render_set_position(matrix, 0)) return false;
    if (orb) drawKameChargeOrb();
    else {
        gDPPipeSync(gDisplayListHead++);
        gDPSetRenderMode(gDisplayListHead++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
        drawKameCore();
        gDPPipeSync(gDisplayListHead++);
        gDPSetRenderMode(gDisplayListHead++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
        drawKameOuter();
    }
    return true;
}

void Kamehameha_Render(void) {
    if (!ItemRules_Active()) return;
    for (s32 i = 0; i < NUM_RACERS; ++i) {
        KameState* state = &sKame[i];
        if (!state->phase || (state->phase == 2 && state->reach <= 0.0f)) continue;
        kame_render_setup();
        if (state->phase == 1) {
            const f32 scale = 0.0175f + 0.065f * (state->duration-state->ticks)/MAX(1,state->duration);
            kame_render_piece(state->origin, -state->heading, 0, scale, scale, true);
        } else {
            const s32 last = (s32)(state->reach / KAME_STEP);
            Vec3f forward = {0.0f,0.0f,1.0f};
            func_802B64C4(forward,state->heading);
            // Merge near-collinear samples into long pieces on flat ground.
            // Limit each piece to 120 units and subdivide hills and crests.
            for (s32 a=0,b; a<last; a=b) {
                for (b=a+1;b<last && b-a<12;) {
                    const s32 candidate=b+1;
                    bool straight=true;
                    for(s32 k=a+1;k<candidate;++k) {
                        const f32 line=state->height[a]+(state->height[candidate]-state->height[a])*
                            (k-a)/(f32)(candidate-a);
                        if(fabsf(state->height[k]-line)>3.0f){straight=false;break;}
                    }
                    if(!straight)break;
                    b=candidate;
                }
                const f32 run=(b-a)*KAME_STEP;
                const f32 rise=state->height[b]-state->height[a];
                Vec3f origin={state->origin[0]+forward[0]*a*KAME_STEP,state->height[a],
                              state->origin[2]+forward[2]*a*KAME_STEP};
                if(!kame_render_piece(origin,-state->heading,(s16)-atan2s(rise,run),
                    KAME_RADIUS*state->widthScale/100.0f,sqrtf(run*run+rise*rise)/100.0f,false))break;
            }
        }
        gDPPipeSync(gDisplayListHead++);
        gDPSetRenderMode(gDisplayListHead++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
        gSPSetGeometryMode(gDisplayListHead++, G_CULL_BACK);
        gSPTexture(gDisplayListHead++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
        gDPSetCombineMode(gDisplayListHead++, G_CC_MODULATEIA, G_CC_MODULATEIA);
    }
}
