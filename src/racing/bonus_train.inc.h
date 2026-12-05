/* Bonus train: independent from the scenery train actors and shell budget. */
#ifndef BONUS_TRAIN_INC_H
#define BONUS_TRAIN_INC_H
#define BONUS_TRAIN_MAX_CARS 75
#define BONUS_TRAIN_SCALE 0.65f
#define BONUS_TRAIN_GROUND_CLEARANCE 2.0f
#define BONUS_TRAIN_GROUND_TOLERANCE 12.0f
#define BONUS_TRAIN_SWAY_PERIOD 420.0f
#define BONUS_TRAIN_FIRST_GAP 90.0f
#define BONUS_TRAIN_CAR_GAP 75.0f
#define BONUS_TRAIN_LIFE 7200
#define BONUS_TRAIN_WHISTLE SOUND_ARG_LOAD(0x19, 0x01, 0x80, 0x0D)
#define BONUS_TRAIN_ROLL SOUND_ARG_LOAD(0x51, 0x01, 0x80, 0x00)
#define BONUS_TRAIN_AUDIO_RANGE 650.0f
#define BONUS_TRAIN_WHISTLE_INTERVAL 240
typedef struct {
    s32 node;
    s32 lap;
    f32 fraction;
    Vec3f pos;
    s16 yaw;
    s16 pitch;
} BonusTrainCursor;
typedef struct {
    bool active;
    bool ending;
    bool engineHitLeader;
    s32 owner;
    s32 pathId;
    s32 cars;
    s32 ticks;
    f32 speed;
    f32 sway;
    s32 bombInterval;
    s32 nextBombTick;
    s32 nextBombForRacer[NUM_RACERS];
    f32 distance;
    f32 endDistance;
    BonusTrainCursor start;
    BonusTrainCursor cursor[BONUS_TRAIN_MAX_CARS];
    bool visible[BONUS_TRAIN_MAX_CARS];
    u8 cooldown[NUM_RACERS];
    Vec3f audioPos;
    Vec3f audioVelocity;
    bool rollingAudio;
    s32 audioCar;
    s32 nextWhistleTick;
} BonusTrain;
// Stable slots for audio emitters, independent of the launching player.
static BonusTrain sBonusTrain[BONUS_TRAIN_MAX_ACTIVE];
static bool drop_train_bonus_bomb(s32 owner, const Vec3f position, s16 yaw, s32 targetId);

static void bonus_train_pose(BonusTrainCursor* p, s32 pathId) {
    const s32 count = gPathCountByPathIndex[pathId];
    const TrackPathPoint* path = gTrackPaths[pathId];
    const TrackPathPoint* a = &path[p->node];
    const TrackPathPoint* b = &path[(p->node+1)%count];
    const f32 dx=b->x-a->x, dy=b->y-a->y, dz=b->z-a->z;
    p->pos[0]=a->x+dx*p->fraction;
    p->pos[1]=a->y+dy*p->fraction+BONUS_TRAIN_GROUND_CLEARANCE;
    p->pos[2]=a->z+dz*p->fraction;
    if (dx*dx+dz*dz>0.01f) {
        p->yaw=(s16)atan2s(dx,dz);
        p->pitch=(s16)-atan2s(dy,sqrtf(dx*dx+dz*dz));
    }
}
static void bonus_train_advance(BonusTrainCursor* p,s32 pathId,f32 distance) {
    const s32 count=gPathCountByPathIndex[pathId];
    const TrackPathPoint* path=gTrackPaths[pathId];
    for(s32 i=0;i<count && distance>0.001f;++i) {
        const TrackPathPoint* a=&path[p->node];
        const TrackPathPoint* b=&path[(p->node+1)%count];
        const f32 dx=b->x-a->x,dy=b->y-a->y,dz=b->z-a->z;
        const f32 len=sqrtf(dx*dx+dy*dy+dz*dz);
        const f32 remaining=len*(1.0f-p->fraction);
        if(len>0.001f && distance<remaining) {
            p->fraction+=distance/len;
            distance=0;
        } else {
            distance-=remaining;
            p->fraction=0;
            if(++p->node>=count){p->node=0;++p->lap;}
        }
    }
    bonus_train_pose(p,pathId);
}
static void bonus_train_fit_to_road(BonusTrainCursor* cursor, f32 sway) {
    const f32 fx = sins(cursor->yaw);
    const f32 fz = coss(cursor->yaw);
    const f32 x = cursor->pos[0] + fz * sway;
    const f32 z = cursor->pos[2] - fx * sway;
    const f32 pathHeight = cursor->pos[1] - BONUS_TRAIN_GROUND_CLEARANCE;
    f32 height;
    s32 surface = find_track_surface_near_height(x, pathHeight, z, BONUS_TRAIN_GROUND_TOLERANCE, &height);
    if (surface >= 0) {
        cursor->pos[0] = x;
        cursor->pos[2] = z;
    } else if (sway != 0.0f) {
        // Keep to the centreline if the sway carries a car beyond the bridge deck.
        surface = find_track_surface_near_height(cursor->pos[0], pathHeight, cursor->pos[2],
                                                 BONUS_TRAIN_GROUND_TOLERANCE, &height);
    }
    // Preserve the waypoint height over gaps or when the only road is on another level.
    if (surface >= 0) {
        const CollisionTriangle* triangle = &gCollisionMesh[surface];
        const f32 slope = -(triangle->normalX * fx + triangle->normalZ * fz) / triangle->normalY;
        cursor->pos[1] = height + BONUS_TRAIN_GROUND_CLEARANCE;
        cursor->pitch = (s16)-atan2s(slope, 1.0f);
    }
}

static f32 bonus_train_offset(s32 car) {
    return car==0?0.0f:BONUS_TRAIN_FIRST_GAP+(car-1)*BONUS_TRAIN_CAR_GAP;
}
static void bonus_train_stop_audio(BonusTrain* t) {
    if (t->rollingAudio) func_800C9EF4(t->audioPos, BONUS_TRAIN_ROLL);
    func_800C99E0(t->audioPos, BONUS_TRAIN_WHISTLE);
    t->rollingAudio = false;
}

static void bonus_train_update_audio(BonusTrain* t) {
    // Listen to the closest visible carriage, not just the locomotive.
    // The emitter storage stays stable for the native spatial audio engine.
    s32 car = -1;
    f32 nearest = BONUS_TRAIN_AUDIO_RANGE * BONUS_TRAIN_AUDIO_RANGE;
    for (s32 j = 0; j < t->cars; ++j) {
        if (!t->visible[j]) continue;
        for (s32 i = 0; i < LocalMP_Count(); ++i) {
            if (!(gPlayers[i].type & PLAYER_EXISTS)) continue;
            const f32 dx = gPlayers[i].pos[0] - t->cursor[j].pos[0];
            const f32 dy = gPlayers[i].pos[1] - t->cursor[j].pos[1];
            const f32 dz = gPlayers[i].pos[2] - t->cursor[j].pos[2];
            const f32 d = dx*dx + dy*dy + dz*dz;
            if (d < nearest) { nearest = d; car = j; }
        }
    }
    if (car < 0) {
        if (t->rollingAudio) bonus_train_stop_audio(t);
        t->audioCar = -1;
        return;
    }
    const BonusTrainCursor* cursor = &t->cursor[car];
    for (s32 axis = 0; axis < 3; ++axis) {
        // Switching between cars must not create an enormous Doppler jump.
        t->audioVelocity[axis] = t->audioCar == car ? cursor->pos[axis] - t->audioPos[axis] : 0.0f;
        t->audioPos[axis] = cursor->pos[axis];
    }
    t->audioCar = car;
    if (!t->rollingAudio) {
        func_800C9D80(t->audioPos, t->audioVelocity, BONUS_TRAIN_ROLL);
        t->rollingAudio = true;
    }
    if (t->ticks >= t->nextWhistleTick) {
        func_800C98B8(t->audioPos, t->audioVelocity, BONUS_TRAIN_WHISTLE);
        t->nextWhistleTick = t->ticks + BONUS_TRAIN_WHISTLE_INTERVAL;
    }
}

bool BonusTrain_GetMapPosition(s32 slot, Vec3f position) {
    if (slot < 0 || slot >= BONUS_TRAIN_MAX_ACTIVE || !ItemRules_Active()) return false;
    const BonusTrain* t = &sBonusTrain[slot];
    if (!t->active) return false;
    for (s32 car = 0; car < t->cars; ++car) {
        if (!t->visible[car]) continue;
        for (s32 axis = 0; axis < 3; ++axis) position[axis] = t->cursor[car].pos[axis];
        return true;
    }
    return false;
}

static bool start_bonus_train(Player* player) {
    const s32 id=player-gPlayerOne;
    if(id<0 || id>=MAX_HUMAN_PLAYERS || !ItemRules_Active() || gModeSelection==BATTLE) return false;
    s32 activeCount = 0;
    BonusTrain* t = NULL;
    for (s32 slot = 0; slot < BONUS_TRAIN_MAX_ACTIVE; ++slot) {
        if (sBonusTrain[slot].active) ++activeCount;
        else if (!t) t = &sBonusTrain[slot];
    }
    // A lower limit never deletes existing trains. Keep the item if full.
    if (!t || activeCount >= bonus_option(BONUS_CFG_TRAIN_ACTIVE)) return false;
    const s32 path=gPathIndexByPlayerId[id];
    if(path<0 || path>=4 || !gTrackPaths[path] || gPathCountByPathIndex[path]<2) return false;
    memset(t,0,sizeof(*t));
    t->active=true;
    t->owner=id;
    t->speed=bonus_option(BONUS_CFG_TRAIN_SPEED);
    t->sway=bonus_option(BONUS_CFG_TRAIN_SWAY);
    t->bombInterval=bonus_option(BONUS_CFG_TRAIN_BOMBS) ? bonus_option(BONUS_CFG_TRAIN_INTERVAL) : 0;
    t->pathId=path;
    t->cars=1+CLAMP(CVarGetInteger("gNumCarriages",5),0,BONUS_TRAIN_MAX_CARS-1);
    t->start.node=gNearestPathPointByPlayerId[id]%gPathCountByPathIndex[path];
    t->start.lap=gLapCountByPlayerId[id];
    // Center of the first engine starts well in front of the owner.
    bonus_train_advance(&t->start,path,80.0f);
    for(s32 i=0;i<t->cars;++i) t->cursor[i]=t->start;
    bonus_train_fit_to_road(&t->cursor[0], 0.0f);
    t->visible[0]=true;
    for (s32 axis = 0; axis < 3; ++axis) t->audioPos[axis] = t->cursor[0].pos[axis];
    t->audioCar = -1;
    t->nextWhistleTick = BONUS_TRAIN_WHISTLE_INTERVAL;
    func_800C9060(id, BONUS_TRAIN_WHISTLE);
    bonus_train_update_audio(t);
    return true;
}
static void bonus_train_hit(BonusTrain* t,s32 owner,s32 car) {
    BonusTrainCursor* p=&t->cursor[car];
    const f32 fx=sins(p->yaw),fz=coss(p->yaw);
    const f32 halfLength=(car==0?72.0f:54.0f)*BONUS_TRAIN_SCALE;
    const s32 count=MIN(NUM_RACERS,LocalMP_RacerCount());
    for(s32 i=0;i<count;++i) {
        Player* target=&gPlayers[i];
        if(i==owner || t->cooldown[i] || !(target->type&PLAYER_EXISTS) ||
           (target->type&(PLAYER_CINEMATIC_MODE|PLAYER_INVISIBLE_OR_BOMB)) ||
           (target->effects&(STAR_EFFECT|BOO_EFFECT)) ||
           (target->lakituProps&(HELD_BY_LAKITU|LAKITU_SCENE))) continue;
        const f32 dx=target->pos[0]-p->pos[0], dz=target->pos[2]-p->pos[2];
        const f32 longitudinal=dx*fx+dz*fz, lateral=dx*fz-dz*fx;
        const f32 radius=target->boundingBoxSize;
        if(fabsf(longitudinal)>halfLength+radius+t->speed*0.5f ||
           fabsf(lateral)>18.0f*BONUS_TRAIN_SCALE+radius ||
           target->pos[1]<p->pos[1]-radius-5.0f ||
           target->pos[1]>p->pos[1]+49.0f*BONUS_TRAIN_SCALE+radius) continue;
        t->cooldown[i]=30;
        if(car==0 && i==gPlayerPositionLUT[0]) t->engineHitLeader=true;
        bonus_train_style_impact(target, (s8)i, fx, fz);
    }
}
static f32 bonus_train_progress(const BonusTrain* t) {
    const BonusTrainCursor* p=&t->cursor[0];
    return p->lap+(p->node+p->fraction)/(f32)gPathCountByPathIndex[t->pathId];
}

static bool bonus_train_reached_leader(BonusTrain* t,s32 owner) {
    const s32 leader=gPlayerPositionLUT[0];
    const s32 count=MIN(NUM_RACERS,LocalMP_RacerCount());
    if(leader<0 || leader>=count || !(gPlayers[leader].type&PLAYER_EXISTS)) return false;
    if(leader==owner) return t->distance>=600.0f; // owner immunity / L test
    if(t->engineHitLeader) return true;
    const BonusTrainCursor* p=&t->cursor[0];
    const Player* target=&gPlayers[leader];
    const f32 dx=target->pos[0]-p->pos[0],dy=target->pos[1]-p->pos[1],dz=target->pos[2]-p->pos[2];
    const f32 longitudinal=dx*sins(p->yaw)+dz*coss(p->yaw);
    if(dx*dx+dz*dz<65.0f*65.0f && fabsf(dy)<50.0f && longitudinal<15.0f) return true;
    // On wide tracks the leader may be outside the train's collision lane.
    // End the route once the engine reaches the leader's race progress.
    const s32 targetPath=gPathIndexByPlayerId[leader];
    if(targetPath<0 || targetPath>=4 || !gPathCountByPathIndex[targetPath]) return false;
    const f32 targetProgress=gLapCountByPlayerId[leader]+
        gNearestPathPointByPlayerId[leader]/(f32)gPathCountByPathIndex[targetPath];
    return t->distance>=80.0f && bonus_train_progress(t)>=targetProgress+0.002f;
}
// Drop only when a valid opponent is close to a visible car. The existing
// interval setting is now a minimum cooldown, not a periodic firing timer.
static void bonus_train_try_bomb(BonusTrain* t,s32 owner) {
    if (t->bombInterval<=0 || t->ticks<t->nextBombTick) return;
    s32 bestCar=-1,bestRacer=-1;
    f32 best=85.0f*85.0f;
    const s32 count=MIN(NUM_RACERS,LocalMP_RacerCount());
    for (s32 car=0;car<t->cars;++car) {
        if (!t->visible[car]) continue;
        const BonusTrainCursor* c=&t->cursor[car];
        for (s32 id=0;id<count;++id) {
            const Player* p=&gPlayers[id];
            if (id==owner || t->ticks<t->nextBombForRacer[id] || !(p->type&PLAYER_EXISTS) ||
                (p->type&(PLAYER_START_SEQUENCE|PLAYER_CINEMATIC_MODE|PLAYER_INVISIBLE_OR_BOMB)) ||
                (p->effects&(STAR_EFFECT|BOO_EFFECT)) || (p->lakituProps&(HELD_BY_LAKITU|LAKITU_SCENE)) ||
                LocalMP_IsFinished(id)) continue;
            const f32 dx=p->pos[0]-c->pos[0],dy=p->pos[1]-c->pos[1],dz=p->pos[2]-c->pos[2];
            const f32 distance=dx*dx+dz*dz;
            if (fabsf(dy)>18.0f || distance>=best) continue;
            struct Collision wall=p->collision;
            Vec3f from={c->pos[0],c->pos[1]+4.0f,c->pos[2]};
            Vec3f to={p->pos[0],p->pos[1],p->pos[2]};
            if (kame_wall_blocked(&wall,from,to)) continue;
            best=distance; bestCar=car; bestRacer=id;
        }
    }
    if (bestCar>=0 && drop_train_bonus_bomb(owner,t->cursor[bestCar].pos,t->cursor[bestCar].yaw,bestRacer)) {
        t->nextBombTick=t->ticks+t->bombInterval;
        t->nextBombForRacer[bestRacer]=t->ticks+MAX(180,t->bombInterval);
    }
}
static void update_bonus_trains(void) {
    for(s32 slot=0;slot<BONUS_TRAIN_MAX_ACTIVE;++slot) {
        BonusTrain* t=&sBonusTrain[slot];
        if(!t->active) continue;
        const s32 id=t->owner;
        if(!ItemRules_Active() || gModeSelection==BATTLE ||
           !gTrackPaths[t->pathId] || gPathCountByPathIndex[t->pathId]<2) {
            bonus_train_stop_audio(t);
            memset(t,0,sizeof(*t)); continue;
        }
        for(s32 i=0;i<NUM_RACERS;++i) if(t->cooldown[i]) --t->cooldown[i];
        t->engineHitLeader=false;
        const f32 previous=t->distance;
        t->distance+=t->speed;
        ++t->ticks;
        for(s32 car=0;car<t->cars;++car) {
            const f32 offset=bonus_train_offset(car);
            if(t->distance<offset) continue;
            const f32 oldTravel=MAX(0.0f,previous-offset);
            const f32 newTravel=t->distance-offset;
            if(t->ending && oldTravel>=t->endDistance) {
                t->visible[car]=false; continue;
            }
            const f32 step=t->ending?MIN(newTravel,t->endDistance)-oldTravel:newTravel-oldTravel;
            if (step > 0) {
                BonusTrainCursor* cursor = &t->cursor[car];
                bonus_train_advance(cursor, t->pathId, step);
                // Each wagon follows the same gentle sway as the engine at this point on the track.
                const f32 sway = t->sway * sinf((oldTravel + step) * (2.0f * M_PI / BONUS_TRAIN_SWAY_PERIOD));
                bonus_train_fit_to_road(cursor, sway);
            }
            t->visible[car]=true;
            bonus_train_hit(t,id,car);
            if(t->ending && newTravel>=t->endDistance) t->visible[car]=false;
        }
        if (!t->ending && (t->ticks >= BONUS_TRAIN_LIFE || bonus_train_reached_leader(t, id))) {
            t->ending = true;
            t->endDistance = t->distance;
            t->visible[0] = false;
        }
        if (!t->ending) bonus_train_try_bomb(t,id);
        bonus_train_update_audio(t);
        if(t->ending && t->distance>=t->endDistance+bonus_train_offset(t->cars-1)) {
            bonus_train_stop_audio(t);
            memset(t,0,sizeof(*t));
        }
    }
}
void BonusTrain_Render(Camera* camera) {
    if(!ItemRules_Active()) return;
    for(s32 slot=0;slot<BONUS_TRAIN_MAX_ACTIVE;++slot) {
        BonusTrain* t=&sBonusTrain[slot];
        if(!t->active) continue;
        for(s32 car=0;car<t->cars;++car) {
            if(!t->visible[car]) continue;
            BonusTrainCursor* p=&t->cursor[car];
            RenderBonusTrainCar(camera,p->pos,p->yaw,p->pitch,car==0,BONUS_TRAIN_SCALE);
        }
    }
}
#endif
