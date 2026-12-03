/* Bonus train: independent from the scenery train actors and shell budget. */
#ifndef BONUS_TRAIN_INC_H
#define BONUS_TRAIN_INC_H
#define BONUS_TRAIN_MAX_CARS 75
#define BONUS_TRAIN_SCALE 0.65f
#define BONUS_TRAIN_SPEED 18.0f
#define BONUS_TRAIN_FIRST_GAP 90.0f
#define BONUS_TRAIN_CAR_GAP 75.0f
#define BONUS_TRAIN_LIFE 7200
#define BONUS_TRAIN_WHISTLE SOUND_ARG_LOAD(0x19, 0x01, 0x80, 0x0D)
#define BONUS_TRAIN_ROLL SOUND_ARG_LOAD(0x51, 0x01, 0x80, 0x01)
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
    bool firstPassDone;
    bool engineHitLeader;
    f32 firstPassProgress;
    s32 pathId;
    s32 cars;
    s32 ticks;
    f32 distance;
    f32 endDistance;
    BonusTrainCursor start;
    BonusTrainCursor cursor[BONUS_TRAIN_MAX_CARS];
    bool visible[BONUS_TRAIN_MAX_CARS];
    u8 cooldown[NUM_RACERS];
    Vec3f audioPos;
    Vec3f audioVelocity;
    bool rollingAudio;
} BonusTrain;
static BonusTrain sBonusTrain[MAX_HUMAN_PLAYERS];

static void bonus_train_pose(BonusTrainCursor* p, s32 pathId) {
    const s32 count = gPathCountByPathIndex[pathId];
    const TrackPathPoint* path = gTrackPaths[pathId];
    const TrackPathPoint* a = &path[p->node];
    const TrackPathPoint* b = &path[(p->node+1)%count];
    const f32 dx=b->x-a->x, dy=b->y-a->y, dz=b->z-a->z;
    p->pos[0]=a->x+dx*p->fraction;
    p->pos[1]=a->y+dy*p->fraction+2.0f;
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
static f32 bonus_train_offset(s32 car) {
    return car==0?0.0f:BONUS_TRAIN_FIRST_GAP+(car-1)*BONUS_TRAIN_CAR_GAP;
}
static void bonus_train_stop_audio(BonusTrain* t) {
    if (t->rollingAudio) func_800C9EF4(t->audioPos, BONUS_TRAIN_ROLL);
    func_800C99E0(t->audioPos, BONUS_TRAIN_WHISTLE);
    t->rollingAudio = false;
}

static void bonus_train_update_audio(BonusTrain* t) {
    s32 car = 0;
    while (car < t->cars && !t->visible[car]) ++car;
    if (car == t->cars) {
        if (t->rollingAudio) bonus_train_stop_audio(t);
        return;
    }
    const BonusTrainCursor* cursor = &t->cursor[car];
    for (s32 axis = 0; axis < 3; ++axis) {
        t->audioVelocity[axis] = cursor->pos[axis] - t->audioPos[axis];
        t->audioPos[axis] = cursor->pos[axis];
    }
    bool near = false;
    for (s32 i = 0; i < LocalMP_Count(); ++i) {
        const f32 dx = gPlayers[i].pos[0] - t->audioPos[0];
        const f32 dz = gPlayers[i].pos[2] - t->audioPos[2];
        if (dx*dx + dz*dz < 500.0f*500.0f) { near = true; break; }
    }
    if (near && !t->rollingAudio) {
        func_800C9D80(t->audioPos, t->audioVelocity, BONUS_TRAIN_ROLL);
        t->rollingAudio = true;
    } else if (!near && t->rollingAudio) {
        func_800C9EF4(t->audioPos, BONUS_TRAIN_ROLL);
        t->rollingAudio = false;
    }
}

bool BonusTrain_GetMapPosition(s32 owner, Vec3f position) {
    if (owner < 0 || owner >= MAX_HUMAN_PLAYERS || !ItemRules_Active()) return false;
    const BonusTrain* t = &sBonusTrain[owner];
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
    if(id<0 || id>=MAX_HUMAN_PLAYERS || !ItemRules_Active() || gModeSelection==BATTLE ||
       sBonusTrain[id].active) return false;
    const s32 path=gPathIndexByPlayerId[id];
    if(path<0 || path>=4 || !gTrackPaths[path] || gPathCountByPathIndex[path]<2) return false;
    BonusTrain* t=&sBonusTrain[id];
    memset(t,0,sizeof(*t));
    t->active=true;
    t->pathId=path;
    t->cars=1+CLAMP(CVarGetInteger("gNumCarriages",5),0,BONUS_TRAIN_MAX_CARS-1);
    t->start.node=gNearestPathPointByPlayerId[id]%gPathCountByPathIndex[path];
    t->start.lap=gLapCountByPlayerId[id];
    // Center of the first engine starts well in front of the owner.
    bonus_train_advance(&t->start,path,80.0f);
    for(s32 i=0;i<t->cars;++i) t->cursor[i]=t->start;
    t->visible[0]=true;
    for (s32 axis = 0; axis < 3; ++axis) t->audioPos[axis] = t->start.pos[axis];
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
        if(fabsf(longitudinal)>halfLength+radius+BONUS_TRAIN_SPEED*0.5f ||
           fabsf(lateral)>18.0f*BONUS_TRAIN_SCALE+radius ||
           target->pos[1]<p->pos[1]-radius-5.0f ||
           target->pos[1]>p->pos[1]+49.0f*BONUS_TRAIN_SCALE+radius) continue;
        t->cooldown[i]=30;
        if(car==0 && i==gPlayerPositionLUT[0]) t->engineHitLeader=true;
        const f32 oldHop=target->kartHopVelocity;
        target->triggers &= ~(HIGH_TUMBLE_TRIGGER|LOW_TUMBLE_TRIGGER|VERTICAL_TUMBLE_TRIGGER);
        func_8008C528(target,(s8)i); // same tumble as a green shell
        target->kartHopVelocity=MIN(15.0f,MAX(oldHop,target->kartHopVelocity*1.35f));
        target->velocity[0]+=fx*5.0f;
        target->velocity[2]+=fz*5.0f;
    }
}
static f32 bonus_train_progress(const BonusTrain* t) {
    const BonusTrainCursor* p=&t->cursor[0];
    return p->lap+(p->node+p->fraction)/(f32)gPathCountByPathIndex[t->pathId];
}

static bool bonus_train_reached_leader(BonusTrain* t,s32 owner) {
    const f32 progress=bonus_train_progress(t);
    // Never end on the same encounter: complete one whole additional circuit
    // from the first interception before chasing the current leader again.
    if(t->firstPassDone && progress<t->firstPassProgress+1.0f) return false;
    const s32 leader=gPlayerPositionLUT[0];
    const s32 count=MIN(NUM_RACERS,LocalMP_RacerCount());
    if(leader<0 || leader>=count || !(gPlayers[leader].type&PLAYER_EXISTS)) return false;
    if(leader==owner) return t->firstPassDone || t->distance>=600.0f; // owner immunity / L test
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
    const f32 lapOffset=t->firstPassDone?1.0f:0.0f;
    return t->distance>=80.0f && progress>=targetProgress+lapOffset+0.002f;
}
static void update_bonus_trains(void) {
    for(s32 id=0;id<MAX_HUMAN_PLAYERS;++id) {
        BonusTrain* t=&sBonusTrain[id];
        if(!t->active) continue;
        if(!ItemRules_Active() || gModeSelection==BATTLE ||
           !gTrackPaths[t->pathId] || gPathCountByPathIndex[t->pathId]<2) {
            bonus_train_stop_audio(t);
            memset(t,0,sizeof(*t)); continue;
        }
        for(s32 i=0;i<NUM_RACERS;++i) if(t->cooldown[i]) --t->cooldown[i];
        t->engineHitLeader=false;
        const f32 previous=t->distance;
        t->distance+=BONUS_TRAIN_SPEED;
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
            if(step>0) bonus_train_advance(&t->cursor[car],t->pathId,step);
            t->visible[car]=true;
            bonus_train_hit(t,id,car);
            if(t->ending && newTravel>=t->endDistance) t->visible[car]=false;
        }
        if(!t->ending) {
            const bool timeout=t->ticks>=BONUS_TRAIN_LIFE;
            const bool reached=!timeout && bonus_train_reached_leader(t,id);
            if(reached && !t->firstPassDone) {
                t->firstPassDone=true;
                t->firstPassProgress=bonus_train_progress(t);
                // Keep all cars active: the second target can be a new leader.
            } else if(timeout || reached) {
                t->ending=true;
                t->endDistance=t->distance;
                t->visible[0]=false;
            }
        }
        bonus_train_update_audio(t);
        if(t->ending && t->distance>=t->endDistance+bonus_train_offset(t->cars-1)) {
            bonus_train_stop_audio(t);
            memset(t,0,sizeof(*t));
        }
    }
}
void BonusTrain_Render(Camera* camera) {
    if(!ItemRules_Active()) return;
    for(s32 id=0;id<MAX_HUMAN_PLAYERS;++id) {
        BonusTrain* t=&sBonusTrain[id];
        if(!t->active) continue;
        for(s32 car=0;car<t->cars;++car) {
            if(!t->visible[car]) continue;
            BonusTrainCursor* p=&t->cursor[car];
            RenderBonusTrainCar(camera,p->pos,p->yaw,p->pitch,car==0,BONUS_TRAIN_SCALE);
        }
    }
}
#endif
