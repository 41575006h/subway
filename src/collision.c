// collision.c - 碰撞偵測實作
#include "collision.h"
#include "world.h"

// 檢查玩家與所有障礙物碰撞
// supportY > 0(站在斜坡/車頂)時,跳過「同跑道」的火車碰撞:
// 否則爬坡到頂端時,玩家碰撞盒前緣會先探入車身(腳未達車頂高度)而誤判撞死
bool CollisionCheckObstacles(const Player *p, const Obstacles *o, float supportY) {
    Rectangle3D pb = PlayerGetBounds(p);

    Rectangle3D colliders[32];
    ObstacleType types[32];
    int count = ObstaclesGetColliders(o, colliders, 32, p->z, types);

    for (int i = 0; i < count; i++) {
        // 玩家在斜坡/車頂上 -> 同跑道火車視為「可站立的表面」,不判定碰撞
        if (supportY > 0.01f && types[i] == OBS_TRAIN &&
            fabsf(colliders[i].x - p->x) < 1.0f) {
            continue;
        }
        if (CheckCollision3D(pb, colliders[i])) {
            return true;  // 撞到障礙
        }
    }

    // 隧道碰撞(類型1中央分隔牆:擋中跑道,跳不過去)
    Rectangle3D tcoll[8];
    int tn = WorldGetTunnelColliders(p->z, tcoll, 8);
    for (int i = 0; i < tn; i++) {
        if (CheckCollision3D(pb, tcoll[i])) {
            return true;  // 撞到分隔牆
        }
    }

    return false;
}

// 擦撞偵測:玩家碰撞盒向外擴張 GRAZE_MARGIN,與「移動中火車」重疊但未真碰撞
bool CollisionCheckGraze(const Player *p, const Obstacles *o) {
    #define GRAZE_MARGIN 0.7f
    Rectangle3D pb = PlayerGetBounds(p);
    Rectangle3D pbWide = {
        pb.x, pb.y, pb.z,
        pb.w + GRAZE_MARGIN * 2.0f,
        pb.h + GRAZE_MARGIN * 2.0f,
        pb.d + GRAZE_MARGIN * 2.0f
    };

    Rectangle3D moving[8];
    int count = ObstaclesGetMovingColliders(o, moving, 8, p->z);
    for (int i = 0; i < count; i++) {
        if (CheckCollision3D(pbWide, moving[i])) {
            return true;  // 擦身而過
        }
    }
    return false;
}

// 計算腳下支撐高度(斜坡/車頂)
float CollisionGetSupportY(const Player *p, const Obstacles *o) {
    bool onRampOrRoof = false;
    return ObstaclesGetSupportY(o, p->x, p->z, p->y, &onRampOrRoof);
}

// 檢查玩家與金幣/道具碰撞
CollisionResult CollisionCheckItems(Player *p, Items *it, int *coinsGained, PowerUpType *power) {
    Rectangle3D pb = PlayerGetBounds(p);
    *coinsGained = 0;
    *power = POWERUP_NONE;

    int gained = ItemsCollect(it, pb, coinsGained, power);
    if (gained > 0 || *power != POWERUP_NONE) {
        return COLLIDE_COIN;
    }
    return COLLIDE_NONE;
}