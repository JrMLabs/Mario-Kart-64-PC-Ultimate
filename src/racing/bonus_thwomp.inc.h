/* Race item using Bowser's Castle's existing archive-backed Thwomp model. */
#ifndef BONUS_THWOMP_INC_H
#define BONUS_THWOMP_INC_H
#include "render_objects.h"
#include <assets/models/common_data.h>
#include <assets/models/tracks/bowsers_castle/bowsers_castle_data.h>
#include <assets/textures/tracks/bowsers_castle/bowsers_castle_data.h>

#define THWOMP_FOLLOW_TICKS 36
#define THWOMP_DROP_TICKS 14
#define THWOMP_HOLD_TICKS 18
#define THWOMP_FADE_TICKS 12
#define THWOMP_TOTAL_TICKS (THWOMP_FOLLOW_TICKS + THWOMP_DROP_TICKS + THWOMP_HOLD_TICKS + THWOMP_FADE_TICKS)
typedef struct {
    bool active;
    s16 age;
    s16 yaw;
    Vec3f pos;
} BonusThwomp;
static BonusThwomp sBonusThwomps[NUM_RACERS];
static Lights1 sBonusThwompLights = gdSPDefLights1(85,85,85,255,255,255,0,120,0);

static bool bonus_thwomp_valid(s32 id) {
    const Player* p=&gPlayers[id];
    return (p->type & PLAYER_EXISTS) &&
        !(p->type & (PLAYER_START_SEQUENCE | PLAYER_CINEMATIC_MODE | PLAYER_INVISIBLE_OR_BOMB)) &&
        !(p->lakituProps & (HELD_BY_LAKITU | LAKITU_SCENE)) &&
        !LocalMP_IsFinished(id);
}

static bool start_bonus_thwomp(Player* owner) {
    if (!ItemRules_Active() || gModeSelection == BATTLE) return false;
    const s32 count=MIN(NUM_RACERS,LocalMP_RacerCount());
    bool started=false;
    for(s32 id=0;id<count;++id) {
        Player* p=&gPlayers[id];
        BonusThwomp* t=&sBonusThwomps[id];
        if(p==owner || t->active || !bonus_thwomp_valid(id)) continue;
        t->active=true;
        t->age=0;
        t->yaw=(s16)(-p->rotation[1]-p->unk_0C0+0x8000);
        t->pos[0]=p->pos[0];
        t->pos[1]=p->pos[1]+75.0f;
        t->pos[2]=p->pos[2];
        started=true;
    }
    return started;
}
static void update_bonus_thwomps(void) {
    if(!ItemRules_Active() || gModeSelection==BATTLE) {
        memset(sBonusThwomps,0,sizeof(sBonusThwomps));
        return;
    }
    bool cpuImpactSound=false;
    for(s32 id=0;id<MIN(NUM_RACERS,LocalMP_RacerCount());++id) {
        BonusThwomp* t=&sBonusThwomps[id];
        if(!t->active) continue;
        Player* p=&gPlayers[id];
        if(!bonus_thwomp_valid(id) || ++t->age>=THWOMP_TOTAL_TICKS) {
            t->active=false;
            continue;
        }
        const s32 impact=THWOMP_FOLLOW_TICKS+THWOMP_DROP_TICKS;
        if(t->age<=impact) {
            t->pos[0]=p->pos[0];
            t->pos[2]=p->pos[2];
            t->yaw=(s16)(-p->rotation[1]-p->unk_0C0+0x8000);
            const f32 progress=CLAMP((t->age-THWOMP_FOLLOW_TICKS)/(f32)THWOMP_DROP_TICKS,0.0f,1.0f);
            t->pos[1]=p->pos[1]+p->boundingBoxSize+75.0f*(1.0f-progress*progress);
        }
        if(t->age==impact) {
            // Exact native Bowser's Castle impact sound. Positional CPU
            // sound is coalesced so a 64-racer field cannot overload audio.
            const u32 sound=SOUND_ARG_LOAD(0x19,0x00,0x80,0x0F);
            if(p->type&PLAYER_HUMAN) func_800C9060(id,sound);
            else if(!cpuImpactSound) {
                func_800C98B8(t->pos,p->velocity,sound);
                cpuImpactSound=true;
            }
            if(!(p->effects&(STAR_EFFECT|BOO_EFFECT|HIT_EFFECT)) &&
               !(p->triggers&THWOMP_SQUISH_TRIGGER)) {
                // Use the original squash state machine. Set the native
                // trigger only for initialization; do not attach a fake
                // scenery-object index to the racer or leave the bit stuck.
                p->triggers|=THWOMP_SQUISH_TRIGGER;
                trigger_squish(p,(s8)id);
                p->triggers&=~THWOMP_SQUISH_TRIGGER;
                p->currentSpeed=0.0f;
                p->speed=0.0f;
                p->velocity[0]=p->velocity[2]=0.0f;
            }
        }
    }
}

void BonusThwomp_Render(Camera* camera) {
    if(!ItemRules_Active()) return;
    for(s32 id=0;id<MIN(NUM_RACERS,LocalMP_RacerCount());++id) {
        BonusThwomp* t=&sBonusThwomps[id];
        if(!t->active) continue;
        const f32 dx=t->pos[0]-camera->pos[0], dz=t->pos[2]-camera->pos[2];
        if(dx*dx+dz*dz>1600000.0f) continue;
        const s32 impact=THWOMP_FOLLOW_TICKS+THWOMP_DROP_TICKS;
        const f32 scale=0.9f*MIN(1.0f,MIN((t->age+1)/6.0f,
            (THWOMP_TOTAL_TICKS-t->age)/(f32)THWOMP_FADE_TICKS));
        const s32 face=t->age<THWOMP_FOLLOW_TICKS?0:(t->age<impact?2:3+(t->age/4)%3);
        Mat4 matrix;
        Vec3s rotation={0,t->yaw,0};
        mtxf_pos_rotation_xyz(matrix,t->pos,rotation);
        for(s32 a=0;a<3;++a)for(s32 b=0;b<3;++b)matrix[a][b]*=scale;
        if(!render_set_position(matrix,0)) continue;
        gDPPipeSync(gDisplayListHead++);
        gSPDisplayList(gDisplayListHead++,(Gfx*)D_0D007828);
        gSPNumLights(gDisplayListHead++,1);
        gSPLight(gDisplayListHead++,&sBonusThwompLights.l[0],LIGHT_1);
        gSPLight(gDisplayListHead++,&sBonusThwompLights.a,LIGHT_2);
        gDPSetTextureLUT(gDisplayListHead++,G_TT_RGBA16);
        gDPLoadTLUT_pal256(gDisplayListHead++,d_course_bowsers_castle_thwomp_tlut);
        rsp_load_texture_mask((u8*)d_course_bowsers_castle_thwomp_faces[face],16,64,4);
        gSPDisplayList(gDisplayListHead++,(Gfx*)d_course_bowsers_castle_dl_thwomp);
        gDPPipeSync(gDisplayListHead++);
        gDPSetTextureLUT(gDisplayListHead++,G_TT_NONE);
        gSPClearGeometryMode(gDisplayListHead++,G_LIGHTING);
        gSPSetGeometryMode(gDisplayListHead++,G_CULL_BACK);
        gDPSetCombineMode(gDisplayListHead++,G_CC_MODULATEIA,G_CC_MODULATEIA);
    }
}
#endif
