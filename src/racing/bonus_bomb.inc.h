/* Throwing item based on the original animated ceremony Bob-omb.
 * The explosion is visual-only after one radial impact; it never creates
 * collidable actors or consumes the shell/banana budgets. */
#ifndef BONUS_BOMB_INC_H
#define BONUS_BOMB_INC_H
#include "math_util_2.h"
#include "code_80057C60.h"
#include "port/interpolation/FrameInterpolation.h"
#include <assets/textures/common_data.h>
#include <assets/models/common_data.h>

#define BONUS_BOMB_POOL 24
#define BONUS_BOMB_EFFECT 144
#define BONUS_BOMB_HELD 3
#define BONUS_BOMB_SIZE 0.40f
#define BONUS_BOMB_BODY_RADIUS 2.2f
typedef struct {
    s32 phase; // 0 free, 1 live, 2 exploded, 3 held
    s32 age;
    s32 owner;
    f32 radius;
    f32 visualRadius;
    s32 fuse;
    Vec3f pos;
    Vec3f vel;
    struct Collision collision;
} BonusBomb;
static BonusBomb sBonusBombs[BONUS_BOMB_POOL];
static Vec3f sBombAudioVelocity = {0.0f,0.0f,0.0f};

static void bonus_bombs_reset(void) {
    for (s32 i=0;i<BONUS_BOMB_POOL;++i)
        if (sBonusBombs[i].phase == 2)
            func_800C99E0(sBonusBombs[i].pos, SOUND_ACTION_EXPLOSION);
    memset(sBonusBombs,0,sizeof(sBonusBombs));
}

static bool bonus_bomb_racer(s32 id) {
    const Player* p=&gPlayers[id];
    return (p->type & PLAYER_EXISTS) &&
        !(p->type & (PLAYER_START_SEQUENCE | PLAYER_CINEMATIC_MODE | PLAYER_INVISIBLE_OR_BOMB)) &&
        !(p->lakituProps & (HELD_BY_LAKITU | LAKITU_SCENE)) && !LocalMP_IsFinished(id);
}

static bool bonus_bomb_is_held(s32 owner) {
    for (s32 i=0;i<BONUS_BOMB_POOL;++i) {
        if (sBonusBombs[i].phase==BONUS_BOMB_HELD && sBonusBombs[i].owner==owner) return true;
    }
    return false;
}

static void position_held_bonus_bomb(BonusBomb* b, Player* p) {
    // Use the kart's physical orientation matrix, just like a held shell.
    // Steering/drift angle is used only when actually throwing forward.
    Vec3f source={p->pos[0],p->pos[1],p->pos[2]};
    for (s32 attempt=0;attempt<3;++attempt) {
        Vec3f offset={0.0f,0.0f,-(p->boundingBoxSize+6.0f-attempt*2.0f)};
        mtxf_translate_vec3f_mat3(offset,p->orientationMatrix);
        b->pos[0]=source[0]+offset[0];
        b->pos[1]=source[1]+offset[1]-0.5f;
        b->pos[2]=source[2]+offset[2];
        copy_collision(&p->collision,&b->collision);
        if (!kame_wall_blocked(&b->collision,source,b->pos)) break;
    }
}

static BonusBomb* allocate_bonus_bomb(s32 owner) {
    for (s32 i=0;i<BONUS_BOMB_POOL;++i) {
        BonusBomb* b=&sBonusBombs[i];
        if (b->phase) continue;
        memset(b,0,sizeof(*b));
        b->owner=owner;
        b->radius=(f32)CLAMP(CVarGetInteger(CVAR_BONUS_BOMB_RADIUS,BONUS_BOMB_RADIUS_DEFAULT),
                             BONUS_BOMB_RADIUS_MIN,BONUS_BOMB_RADIUS_MAX);
        b->fuse=bonus_option(BONUS_CFG_BOMB_FUSE);
        b->visualRadius=b->radius*2.0f*bonus_option(BONUS_CFG_BOMB_VISUAL)/100.0f;
        return b;
    }
    return NULL;
}

static bool start_bonus_bomb(Player* p) {
    if (!ItemRules_Active() || gModeSelection == BATTLE) return false;
    BonusBomb* b=allocate_bonus_bomb(p-gPlayerOne);
    if (!b) return false;
    b->phase=BONUS_BOMB_HELD;
    position_held_bonus_bomb(b,p);
    return true;
}

static bool drop_train_bonus_bomb(s32 owner, const Vec3f position, s16 yaw, s32 targetId) {
    Player* target=&gPlayers[targetId];
    const f32 dx=target->pos[0]-position[0], dz=target->pos[2]-position[2];
    const f32 distance=sqrtf(dx*dx+dz*dz);
    const f32 fx=distance>0.01f?dx/distance:sins(yaw);
    const f32 fz=distance>0.01f?dz/distance:coss(yaw);
    Vec3f source={position[0],position[1]+4.0f,position[2]};
    Vec3f spawn={source[0]+fx*8.0f,source[1],source[2]+fz*8.0f};
    struct Collision probe=target->collision;
    if (kame_wall_blocked(&probe,source,spawn)) return false;
    BonusBomb* b=allocate_bonus_bomb(owner);
    if (!b) return false;
    for (s32 axis=0;axis<3;++axis) b->pos[axis]=spawn[axis];
    copy_collision(&target->collision,&b->collision);
    const f32 speed=CLAMP(distance/14.0f,1.0f,6.0f);
    b->vel[0]=fx*speed; b->vel[1]=2.0f; b->vel[2]=fz*speed;
    b->phase=1;
    return true;
}

static void release_bonus_bomb(BonusBomb* b, Player* p, const struct Controller* c) {
    b->phase=1;
    b->age=0;
    const bool rear=c->rawStickY < THROW_SHELL_BACKWARDS;
    const s16 heading=(s16)(p->rotation[1]+p->unk_0C0+(rear?0x8000:0));
    const f32 launch=rear?5.0f:MAX(6.5f,p->speed+3.0f)*bonus_option(BONUS_CFG_BOMB_THROW)/100.0f;
    Vec3f offset={0.0f,0.0f,p->boundingBoxSize+6.0f};
    Vec3f forward={0.0f,0.0f,launch};
    func_802B64C4(offset,heading);
    func_802B64C4(forward,heading);
    if (!rear) {
        b->pos[0]=p->pos[0]+offset[0];
        b->pos[1]=p->pos[1]+2.0f;
        b->pos[2]=p->pos[2]+offset[2];
    }
    b->vel[0]=rear?0.0f:forward[0];
    b->vel[1]=rear?0.0f:3.4f;
    b->vel[2]=rear?0.0f:forward[2];
    copy_collision(&p->collision,&b->collision);
    Vec3f source={p->pos[0],p->pos[1]+2.0f,p->pos[2]};
    if (!rear && kame_wall_blocked(&b->collision,source,b->pos)) {
        // Start on the kart side of the wall, then let the flight physics rebound.
        for (s32 axis=0;axis<3;++axis) b->pos[axis]=source[axis];
        copy_collision(&p->collision,&b->collision);
    }
    func_800C9060((u8)b->owner,SOUND_ARG_LOAD(0x19,0x00,0x80,0x04));
}

static void bonus_bomb_explode(BonusBomb* b) {
    b->phase=2;
    b->age=0;
    b->vel[0]=b->vel[1]=b->vel[2]=0.0f;
    func_800C98B8(b->pos,sBombAudioVelocity,SOUND_ACTION_EXPLOSION);
    const s32 count=MIN(NUM_RACERS,LocalMP_RacerCount());
    for (s32 id=0;id<count;++id) {
        if (!bonus_bomb_racer(id)) continue;
        Player* p=&gPlayers[id];
        if (p->effects & (STAR_EFFECT | BOO_EFFECT)) continue;
        const f32 dx=p->pos[0]-b->pos[0], dy=p->pos[1]-b->pos[1], dz=p->pos[2]-b->pos[2];
        const f32 distance=sqrtf(dx*dx+dz*dz);
        if (distance > b->radius+p->boundingBoxSize || fabsf(dy) > b->radius*0.45f+p->boundingBoxSize) continue;
        struct Collision probe=b->collision;
        Vec3f target={p->pos[0],p->pos[1],p->pos[2]};
        if (kame_wall_blocked(&probe,b->pos,target)) continue;
        const f32 fx=distance>0.01f?dx/distance:0.0f;
        const f32 fz=distance>0.01f?dz/distance:0.0f;
        bonus_train_style_impact(p,(s8)id,fx,fz);
    }
}

// Reflect only the inward horizontal component, retaining tangential speed.
static void bonus_bomb_reflect_wall(BonusBomb* b, const f32* normal, f32 distance, Vec3f next) {
    const f32 lengthSq=normal[0]*normal[0]+normal[2]*normal[2];
    if (lengthSq<0.01f) return;
    const f32 invLength=1.0f/sqrtf(lengthSq);
    const f32 nx=normal[0]*invLength, nz=normal[2]*invLength;
    const f32 inward=b->vel[0]*nx+b->vel[2]*nz;
    if (inward<0.0f) {
        b->vel[0]-=1.65f*inward*nx;
        b->vel[2]-=1.65f*inward*nz;
    }
    const f32 correction=(-distance+0.05f)*invLength;
    next[0]+=normal[0]*invLength*correction;
    next[2]+=normal[2]*invLength*correction;
}

static bool bonus_bomb_hits_racer(const BonusBomb* b) {
    for (s32 id=0;id<MIN(NUM_RACERS,LocalMP_RacerCount());++id) {
        if (id==b->owner || !bonus_bomb_racer(id)) continue;
        const Player* p=&gPlayers[id];
        const f32 dx=p->pos[0]-b->pos[0], dy=p->pos[1]-b->pos[1], dz=p->pos[2]-b->pos[2];
        const f32 r=p->boundingBoxSize+3.5f;
        if (dx*dx+dy*dy+dz*dz<r*r) {
            struct Collision probe=b->collision;
            if (!kame_wall_blocked(&probe,b->pos,p->pos)) return true;
        }
    }
    return false;
}

static bool bonus_bomb_move(BonusBomb* b) {
    // At higher throw strengths, subdivide travel into short collision steps.
    const f32 speed=sqrtf(b->vel[0]*b->vel[0]+b->vel[1]*b->vel[1]+b->vel[2]*b->vel[2]);
    const s32 steps=CLAMP((s32)ceilf(speed/2.0f),1,128);
    const f32 dt=1.0f/steps;
    bool groundFriction=false;
    for (s32 step=0;step<steps;++step) {
        Vec3f next={b->pos[0]+b->vel[0]*dt,b->pos[1]+b->vel[1]*dt,b->pos[2]+b->vel[2]*dt};
        b->vel[1]=MAX(-8.0f,b->vel[1]-0.24f*dt);
        if (kame_wall_blocked(&b->collision,b->pos,next)) {
            if (b->collision.surfaceDistance[0]<0.0f)
                bonus_bomb_reflect_wall(b,b->collision.unk48,b->collision.surfaceDistance[0],next);
            if (b->collision.surfaceDistance[1]<0.0f)
                bonus_bomb_reflect_wall(b,b->collision.unk54,b->collision.surfaceDistance[1],next);
            // Do not advance into a wall when a corner cannot be resolved.
            if (kame_wall_blocked(&b->collision,b->pos,next)) {
                next[0]=b->pos[0]; next[2]=b->pos[2];
            }
        }
        check_bounding_collision(&b->collision,BONUS_BOMB_BODY_RADIUS,next[0],next[1],next[2]);
        if (b->vel[1]<=0.0f && b->collision.unk34 && b->collision.surfaceDistance[2]<=0.0f) {
            const f32 correction=-b->collision.surfaceDistance[2];
            for (s32 axis=0;axis<3;++axis) next[axis]+=b->collision.orientationVector[axis]*correction;
            b->vel[1]=fabsf(b->vel[1])>1.3f?-b->vel[1]*0.30f:0.0f;
            if (!groundFriction) {
                b->vel[0]*=0.70f; b->vel[2]*=0.70f;
                groundFriction=true;
            }
        }
        for (s32 axis=0;axis<3;++axis) b->pos[axis]=next[axis];
        if (bonus_bomb_hits_racer(b)) return true;
    }
    return false;
}

static void update_bonus_bombs(void) {
    if (!ItemRules_Active() || gModeSelection==BATTLE) {
        bonus_bombs_reset();
        return;
    }
    for (s32 i=0;i<BONUS_BOMB_POOL;++i) {
        BonusBomb* b=&sBonusBombs[i];
        if (!b->phase) continue;
        ++b->age;
        if (b->phase==BONUS_BOMB_HELD) {
            if (!bonus_bomb_racer(b->owner)) {
                b->phase=0;
                continue;
            }
            Player* owner=&gPlayers[b->owner];
            const struct Controller cpuController = {0};
            const struct Controller* controller = (owner->type & PLAYER_HUMAN) && b->owner < MAX_HUMAN_PLAYERS
                ? &gControllers[b->owner] : &cpuController;
            position_held_bonus_bomb(b,owner);
            if (bonus_bomb_hits_racer(b)) bonus_bomb_explode(b);
            else if (!(controller->button & Z_TRIG)) release_bonus_bomb(b,owner,controller);
            continue;
        }
        if (b->phase==2) {
            if (b->age>=BONUS_BOMB_EFFECT) {
                func_800C99E0(b->pos,SOUND_ACTION_EXPLOSION);
                b->phase=0;
            }
            continue;
        }
        const bool hit=bonus_bomb_move(b);
        if (hit || b->age>=b->fuse) bonus_bomb_explode(b);
    }
}

static bool bonus_bomb_visible(const BonusBomb* b, Camera* camera) {
    const f32 dx=b->pos[0]-camera->pos[0], dz=b->pos[2]-camera->pos[2];
    return dx*dx+dz*dz<1600000.0f;
}

extern const char* BonusBomb_BodyTexture(s32 frame);

// Reuse the original bomb kart's three animated spark layers, scaled
// to the larger throwable bomb. Animation depends only on simulation age.
static void bonus_bomb_render_fuse(const BonusBomb* b, const Vec3f bodyPos,
                                   u16 yaw, uintptr_t tag) {
    static const u8 colors[3][3]={{255,255,255},{255,255,0},{255,65,0}};
    static const u16 roll[3]={0,0x6000,0xA000};
    const s32 tick=b->age/2;
    Vec3f tip={bodyPos[0],bodyPos[1]+4.0f*(BONUS_BOMB_SIZE/0.2f),bodyPos[2]};
    gDPSetTextureLUT(gDisplayListHead++,G_TT_NONE);
    gSPTexture(gDisplayListHead++,0xFFFF,0xFFFF,0,G_TX_RENDERTILE,G_ON);
    func_8004B414(0,0,0,255);
    for(s32 j=0;j<3;++j) {
        if(gMatrixHudCount>=MTX_HUD_POOL_SIZE_MAX) break;
        const s32 phase=tick+j;
        const u8* color=colors[phase%3];
        const f32 scale=(0.20f+0.035f*sins((u16)(b->age*2300+j*11000)))*(j==0?1.0f:0.80f);
        Vec3su rot={0,yaw,(u16)(roll[j]+(j==0?0:((b->age%16)-8)*256))};
        FrameInterpolation_RecordOpenChild("bonus_bomb_fuse",tag*4+j);
        func_8004B138(color[0],color[1],color[2],255);
        func_80044BF8((u8*)common_texture_particle_spark[phase%4],32,32);
        func_800431B0(tip,rot,scale,(Vtx*)D_0D005AE0);
        FrameInterpolation_RecordCloseChild();
    }
    gSPTexture(gDisplayListHead++,1,1,0,G_TX_RENDERTILE,G_OFF);
}

void BonusBomb_Render(Camera* camera,s32 cameraId) {
    if (!ItemRules_Active()) return;
    for (s32 i=0;i<BONUS_BOMB_POOL;++i) {
        BonusBomb* b=&sBonusBombs[i];
        if ((b->phase!=1 && b->phase!=BONUS_BOMB_HELD) || !bonus_bomb_visible(b,camera)) continue;
        if (gMatrixHudCount>=MTX_HUD_POOL_SIZE_MAX-4) return;
        Vec3f pos={b->pos[0],b->pos[1]+1.0f,b->pos[2]};
        Vec3su rot={0,(u16)func_800418AC(pos[0],pos[2],camera->pos),0x8000};
        FrameInterpolation_RecordOpenChild("bonus_bomb",(uintptr_t)((i<<8)|cameraId));
        gDPPipeSync(gDisplayListHead++);
        gSPDisplayList(gDisplayListHead++,(Gfx*)D_0D007E98);
        gDPSetTextureLUT(gDisplayListHead++,G_TT_RGBA16);
        gSPTexture(gDisplayListHead++,0xFFFF,0xFFFF,0,G_TX_RENDERTILE,G_ON);
        func_8004B310(255);
        gDPLoadTLUT_pal256(gDisplayListHead++,common_tlut_bomb);
        rsp_load_texture((u8*)BonusBomb_BodyTexture((b->age/4)%4),32,32);
        func_800431B0(pos,rot,BONUS_BOMB_SIZE,(Vtx*)D_0D005AE0);
        gDPPipeSync(gDisplayListHead++);
        gSPDisplayList(gDisplayListHead++,(Gfx*)D_0D007B00);
        gDPSetTextureLUT(gDisplayListHead++,G_TT_NONE);
        bonus_bomb_render_fuse(b,pos,rot[1],(uintptr_t)((i<<8)|cameraId));
        FrameInterpolation_RecordCloseChild();
    }
}

static void bonus_bomb_puff(Camera* camera,Vec3f pos,f32 scale,s32 alpha,
                            s32 pr,s32 pg,s32 pb,s32 er,s32 eg,s32 eb,uintptr_t tag) {
    if (gMatrixHudCount>=MTX_HUD_POOL_SIZE_MAX || alpha<=0) return;
    Vec3su rot={0,(u16)func_800418AC(pos[0],pos[2],camera->pos),0x8000};
    FrameInterpolation_RecordOpenChild("bonus_bomb_fx",tag);
    set_color_render(pr,pg,pb,er,eg,eb,CLAMP(alpha,0,255));
    func_800431B0(pos,rot,scale,(Vtx*)D_0D005AE0);
    FrameInterpolation_RecordCloseChild();
}

// The shared native smoke pass already has a depth-tested translucent
// intensity-texture pipeline. Render fire and smoke with the original
// soft-edged textures, then native sparks on top; no custom archive needed.
void BonusBomb_RenderExplosion(Camera* camera,s32 cameraId) {
    if (!ItemRules_Active()) return;
    bool sparks=false;
    s32 budget=192;
    for (s32 i=0;i<BONUS_BOMB_POOL && budget>0;++i) {
        BonusBomb* b=&sBonusBombs[i];
        if (b->phase!=2 || !bonus_bomb_visible(b,camera)) continue;
        const f32 age=b->age*0.5f;
        const f32 reach=b->visualRadius;
        const uintptr_t base=(uintptr_t)((i<<16)|(cameraId<<8));
        if (age<28.0f) {
            // White/yellow core followed by twelve orange lobes expanding outward.
            const f32 p=MIN(1.0f,(age+1.0f)/14.0f);
            const s32 alpha=(s32)(255.0f*MAX(0.0f,1.0f-age/28.0f));
            Vec3f center={b->pos[0],b->pos[1]+reach*0.22f*p,b->pos[2]};
            bonus_bomb_puff(camera,center,reach*(0.012f+0.026f*p),alpha,
                255,255,190,255,85,0,base);
            --budget;
            for (s32 j=0;j<12 && budget>0;++j) {
                const s16 yaw=(s16)(j*65536/12+i*941);
                Vec3f pos={b->pos[0]+sins(yaw)*reach*0.48f*p,
                           b->pos[1]+reach*(0.12f+0.11f*(j%3))*p,
                           b->pos[2]+coss(yaw)*reach*0.48f*p};
                bonus_bomb_puff(camera,pos,reach*(0.010f+0.014f*p),alpha,
                    255,211,70,230,38,0,base+1+j);
                --budget;
            }
            // Short-lived ring at the edge of the growing blast.
            if (age<18.0f) for (s32 j=0;j<20 && budget>0;++j) {
                const s16 yaw=(s16)(j*65536/20);
                const f32 r=reach*MIN(1.0f,(age+1.0f)/10.0f);
                Vec3f pos={b->pos[0]+sins(yaw)*r,b->pos[1]+2.0f,b->pos[2]+coss(yaw)*r};
                bonus_bomb_puff(camera,pos,reach*0.008f,(s32)(170*(1-age/18)),
                    255,235,130,255,110,15,base+16+j);
                --budget;
            }
        }
        if (age>=10.0f) {
            const f32 p=CLAMP((age-10.0f)/62.0f,0.0f,1.0f);
            const s32 alpha=(s32)(190.0f*MIN(1.0f,(age-10.0f)/10.0f)*(1.0f-p));
            for (s32 j=0;j<12 && budget>0;++j) {
                const s16 yaw=(s16)(j*65536/12+i*1877);
                const f32 r=reach*(0.27f+0.38f*p);
                Vec3f pos={b->pos[0]+sins(yaw)*r,
                           b->pos[1]+reach*(0.22f+0.65f*p+0.07f*(j%3)),
                           b->pos[2]+coss(yaw)*r};
                bonus_bomb_puff(camera,pos,reach*(0.014f+0.010f*p),alpha,
                    145,135,125,43,38,36,base+40+j);
                --budget;
            }
        }
        if (b->age<50) sparks=true;
    }
    if (!sparks || budget<=0) return;
    for (s32 i=0;i<BONUS_BOMB_POOL && budget>0;++i) {
        BonusBomb* b=&sBonusBombs[i];
        if (b->phase!=2 || b->age>=50 || !bonus_bomb_visible(b,camera)) continue;
        const f32 p=(b->age+1)/50.0f;
        load_texture_block_i8_nomirror((u8*)common_texture_particle_spark[(s32)(p*3.0f)],32,32);
        for (s32 j=0;j<16 && budget>0;++j) {
            const s16 yaw=(s16)(j*4096+i*1613);
            const f32 r=b->visualRadius*(0.15f+0.9f*p);
            Vec3f pos={b->pos[0]+sins(yaw)*r,
                       b->pos[1]+b->visualRadius*(0.15f+0.6f*p*(1.0f-p)*4.0f),
                       b->pos[2]+coss(yaw)*r};
            bonus_bomb_puff(camera,pos,0.50f+0.50f*(1.0f-p),(s32)(255*(1.0f-p)),
                255,255,180,255,80,0,(uintptr_t)((i<<16)|(cameraId<<8)|64|j));
            --budget;
        }
    }
}
#endif
