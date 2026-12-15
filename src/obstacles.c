// obstacles.c - 障礙物實作
#include "obstacles.h"
#include "world.h"
#include <stdlib.h>

// 初始化障礙物系統
void ObstaclesInit(Obstacles *o) {
    for (int i = 0; i < 48; i++) {
        o->pool[i].active = false;
    }
    o->cursorZ = -30.0f;          // 第一排往前 30
    o->nextInterval = 15.0f;
}

// 找一個可用的(未使用)障礙物
static Obstacle *FindFree(Obstacles *o) {
    for (int i = 0; i < 48; i++) {
        if (!o->pool[i].active) return &o->pool[i];
    }
    return NULL;  // 池滿
}

// 設定一個路障(跳過)
static void SetBarrier(Obstacle *ob, float z, int lane) {
    ob->type = OBS_BARRIER;
    ob->lane = lane;
    ob->x = LaneX(lane);
    ob->y = 0.6f;             // 中心高度(0~1.2;低矮路障,一般跳躍可跨越,下方無空隙無法滑行)
    ob->z = z;
    ob->w = LANE_WIDTH * 0.8f;
    ob->h = 1.2f;
    ob->d = 0.6f;
    ob->active = true;
    ob->moving = false;
    ob->moveSpeed = 0;
}

// 設定一個橫桿(滑行通過)
static void SetOverhead(Obstacle *ob, float z, int lane) {
    ob->type = OBS_OVERHEAD;
    ob->lane = lane;
    ob->x = LaneX(lane);
    ob->y = 1.8f;             // 橫桿中心(1.1~2.5;下方留 1.1 空隙供滑行,上方封死防止跳過)
    ob->z = z;
    ob->w = LANE_WIDTH * 0.9f;
    ob->h = 1.4f;
    ob->d = 0.4f;
    ob->active = true;
    ob->moving = false;
    ob->moveSpeed = 0;
}

// 設定全封閉牆面(完整阻擋,高度 > 跳躍頂點 3.58,無法跳過,只能換跑道)
static void SetComposite(Obstacle *ob, float z, int lane) {
    ob->type = OBS_COMPOSITE;
    ob->lane = lane;
    ob->x = LaneX(lane);
    ob->y = 1.9f;             // 中心高度(0~3.8;高于跳躍頂點 3.58,不可跨越)
    ob->z = z;
    ob->w = LANE_WIDTH * 0.9f;
    ob->h = 3.8f;
    ob->d = 0.6f;
    ob->active = true;
    ob->moving = false;
    ob->moveSpeed = 0;
}

// 設定一台火車(換跑道閃避;車身加高,一般跳躍無法上車頂)
static void SetTrain(Obstacle *ob, float z, int lane) {
    ob->type = OBS_TRAIN;
    ob->lane = lane;
    ob->x = LaneX(lane);
    ob->y = RAMP_HEIGHT * 0.5f;   // 中心高度(車頂 = RAMP_HEIGHT = 4.2)
    ob->z = z;
    ob->w = LANE_WIDTH * 0.9f;
    ob->h = RAMP_HEIGHT;          // 車高 = 4.2(> 跳躍頂點 3.58)
    ob->d = 13.0f;            // 車身長
    ob->active = true;
    ob->moving = false;
    ob->moveSpeed = 0;
}

// 設定一個黃色斜坡(放在靜止火車後方 +z 側,可走上車頂)
static void SetRamp(Obstacle *ob, float trainZ, int lane) {
    ob->type = OBS_RAMP;
    ob->lane = lane;
    ob->x = LaneX(lane);
    ob->y = RAMP_HEIGHT * 0.5f;
    ob->z = trainZ + 13.0f * 0.5f + RAMP_DEPTH * 0.5f;  // 火車後端(+z)接斜坡底
    ob->w = LANE_WIDTH * 0.9f;
    ob->h = RAMP_HEIGHT;
    ob->d = RAMP_DEPTH;
    ob->active = true;
    ob->moving = false;
    ob->moveSpeed = 0;
}

// ===== 連段組合模式 =====
// 連段 = 一序列有節奏的排(連跳/連滑/跳滑交替/換道火陣/封鎖跳)
// 間距隨玩家速度縮放,確保任何速度下節奏都成立

typedef struct {
    const char *name;
    int minDist;              // 解鎖距離(公尺)
    int rows;                 // 排數
    float spacingMult;        // 排間距 = playerSpeed * spacingMult
    float minSpacing;         // 最小間距
    ObstacleType rowType[4];  // 每排類型
    int laneMode;             // 0=同跑道  1=火車鋸齒  2=雙封鎖+自由道
} ComboPattern;

static const ComboPattern PATTERNS[] = {
    // name            minDist rows mult   min    rowType                                laneMode
    { "JumpChain",      120,   3, 0.72f, 6.0f, { OBS_BARRIER,  OBS_BARRIER,  OBS_BARRIER,  0 }, 0 },
    { "SlideChain",     220,   3, 0.62f, 5.0f, { OBS_OVERHEAD, OBS_OVERHEAD, OBS_OVERHEAD, 0 }, 0 },
    { "WallJump",       320,   2, 0.65f, 5.0f, { OBS_COMPOSITE, OBS_BARRIER, 0,            0 }, 2 },
    { "JumpSlideMix",   450,   3, 0.68f, 5.5f, { OBS_BARRIER,  OBS_OVERHEAD, OBS_BARRIER,  0 }, 0 },
    { "TrainZigzag",    600,   2, 0.0f,  0.0f, { OBS_TRAIN,    OBS_TRAIN,    0,            0 }, 1 },
};
#define PATTERN_COUNT ((int)(sizeof(PATTERNS) / sizeof(PATTERNS[0])))

// 依類型生成單一障礙(供連段使用)
static void SpawnTyped(Obstacles *o, ObstacleType t, float z, int lane) {
    Obstacle *ob = FindFree(o);
    if (!ob) return;
    switch (t) {
        case OBS_BARRIER:   SetBarrier(ob, z, lane);   break;
        case OBS_OVERHEAD:  SetOverhead(ob, z, lane);  break;
        case OBS_COMPOSITE: SetComposite(ob, z, lane); break;
        case OBS_TRAIN:     SetTrain(ob, z, lane);     break;
        default: break;
    }
}

// 生成一個連段,回傳連段總長度(z 方向)
static float SpawnPattern(Obstacles *o, float z, int patIdx, float playerSpeed) {
    const ComboPattern *p = &PATTERNS[patIdx];

    // 換道火陣:兩排各擋 2 道、共享 1 道,自由道相異(強迫連續換道)
    if (p->laneMode == 1) {
        float spacing = 13.0f + 5.0f + playerSpeed * 0.7f;  // 車長 + 反應空隙
        int f1 = GetRandomValue(0, 2);                       // 第一排自由道
        int f2 = (f1 + 1 + GetRandomValue(0, 1)) % 3;        // 第二排自由道(與 f1 不同)
        for (int lane = 0; lane < 3; lane++) {
            if (lane != f1) SpawnTyped(o, OBS_TRAIN, z, lane);
            if (lane != f2) SpawnTyped(o, OBS_TRAIN, z - spacing, lane);
        }
        return spacing;
    }

    // 封鎖跳:第一排牆面擋 2 道,第二排在自由道放路障(換道後接跳)
    if (p->laneMode == 2) {
        float spacing = fmaxf(p->minSpacing, playerSpeed * p->spacingMult);
        int freeLane = GetRandomValue(0, 2);
        for (int lane = 0; lane < 3; lane++)
            if (lane != freeLane) SpawnTyped(o, OBS_COMPOSITE, z, lane);
        SpawnTyped(o, p->rowType[1], z - spacing, freeLane);
        return spacing;
    }

    // 同跑道節奏連段(連跳/連滑/跳滑交替)
    float spacing = fmaxf(p->minSpacing, playerSpeed * p->spacingMult);
    int lane = GetRandomValue(0, 2);
    for (int i = 0; i < p->rows; i++)
        SpawnTyped(o, p->rowType[i], z - spacing * (float)i, lane);
    return spacing * (float)(p->rows - 1);
}

// 生成一排障礙物(在指定 z)
static void SpawnRow(Obstacles *o, float z) {
    // 決定這排有幾個障礙(1~2 個,至少留一個跑道可走)
    int count = GetRandomValue(1, 2);
    int usedLanes[3] = { false, false, false };

    for (int i = 0; i < count; i++) {
        // 隨機挑一個沒用過的跑道
        int lane = GetRandomValue(0, 2);
        int tries = 0;
        while (usedLanes[lane] && tries < 3) {
            lane = (lane + 1) % 3;
            tries++;
        }
        if (usedLanes[lane]) continue;  // 三個都用了(理論上不會)
        usedLanes[lane] = true;

        Obstacle *ob = FindFree(o);
        if (!ob) return;  // 池滿

        // 隨機決定類型(多元障礙:低障/高障/複合/火車)
        int r = GetRandomValue(0, 19);
        if (r < 5) {
            SetBarrier(ob, z, lane);          // 25% 低矮路障(跳)
        } else if (r < 9) {
            SetOverhead(ob, z, lane);         // 20% 高架路障(滑)
        } else if (r < 12) {
            SetComposite(ob, z, lane);        // 15% 全封閉牆面(只能換道)
        } else {
            SetTrain(ob, z, lane);            // 40% 火車
            // 25% 機率是"開過來的火車"(往玩家方向移動,有大燈)
            if (GetRandomValue(0, 100) < 25) {
                ob->moving = true;
                ob->moveSpeed = 6.0f + (float)GetRandomValue(0, 60) / 10.0f;
            } else if (GetRandomValue(0, 100) < 45) {
                // 靜止火車:後方 45% 機率加黃色斜坡(可走上車頂)
                Obstacle *ramp = FindFree(o);
                if (ramp) SetRamp(ramp, z, lane);
            }
        }
    }
}

// 更新障礙物
void ObstaclesUpdate(Obstacles *o, float playerZ, float dt, float playerSpeed) {
    (void)dt;
    (void)playerSpeed;

    // --- 生成:確保前方 SPAWN_AHEAD 範圍都有障礙 ---
    // 游標往前推進(更負),直到填滿前方區域
    // 動態難度:速度越快,生成間距等比例拉長(避免高速死局)
    float speedRatio = playerSpeed / BASE_SPEED;
    if (speedRatio < 1.0f) speedRatio = 1.0f;
    int guard = 0;
    while (o->cursorZ > playerZ - SPAWN_AHEAD && guard < 20) {
        // 游標在隧道內 -> 跳過隧道(隧道內不生成障礙物)
        float exitZ = WorldTunnelExit(o->cursorZ);
        if (exitZ < o->cursorZ) {
            o->cursorZ = exitZ - 10.0f;  // 跳到隧道遠端 + 10m 緩衝
            guard++;
            continue;
        }

        float dist = -playerZ;   // 已跑距離(連段解鎖用)

        // 連段機率隨距離提升(8% -> 45%)
        float patChance = 0.08f + dist / 2000.0f;
        if (patChance > 0.45f) patChance = 0.45f;

        int patIdx = -1;
        if (GetRandomValue(0, 99) < (int)(patChance * 100.0f)) {
            int unlocked[PATTERN_COUNT];
            int n = 0;
            for (int i = 0; i < PATTERN_COUNT; i++)
                if (dist >= (float)PATTERNS[i].minDist) unlocked[n++] = i;
            if (n > 0) patIdx = unlocked[GetRandomValue(0, n - 1)];
        }

        if (patIdx >= 0) {
            // 生成連段;35% 機率短喘息(連段接連段),否則正常喘息
            float len = SpawnPattern(o, o->cursorZ, patIdx, playerSpeed);
            o->cursorZ -= len;
            if (GetRandomValue(0, 99) < 35)
                o->nextInterval = (6.0f + (float)GetRandomValue(0, 30) / 10.0f) * speedRatio;
            else
                o->nextInterval = (10.0f + (float)GetRandomValue(0, 60) / 10.0f) * speedRatio;
        } else {
            SpawnRow(o, o->cursorZ);
            o->cursorZ -= o->nextInterval;
            // 隨機間距 12~20,依速度比例拉長
            o->nextInterval = (12.0f + (float)GetRandomValue(0, 80) / 10.0f) * speedRatio;
        }
        guard++;
    }

    // --- 回收 + 火車移動 ---
    for (int i = 0; i < 48; i++) {
        Obstacle *ob = &o->pool[i];
        if (!ob->active) continue;

        // 火車移動(往玩家方向,即 +z)
        if (ob->moving) {
            ob->z += ob->moveSpeed * dt;
        }

        // 落到玩家後方 -> 回收
        if (ob->z > playerZ + RECYCLE_BEHIND) {
            ob->active = false;
        }
    }
}

// 繪製障礙物
void ObstaclesDraw(const Obstacles *o, float playerZ) {
    for (int i = 0; i < 48; i++) {
        const Obstacle *ob = &o->pool[i];
        if (!ob->active) continue;

        // 只繪製視野內的
        if (ob->z > playerZ + RECYCLE_BEHIND || ob->z < playerZ - SPAWN_AHEAD - 20.0f)
            continue;

        switch (ob->type) {
            case OBS_BARRIER: {
                // 路障:紅白條紋
                DrawCube((Vector3){ ob->x, ob->y, ob->z }, ob->w, ob->h, ob->d, COL_OBSTACLE);
                // 頂部白條
                DrawCube((Vector3){ ob->x, ob->y + ob->h * 0.3f, ob->z },
                         ob->w + 0.05f, ob->h * 0.25f, ob->d + 0.05f,
                         CLITERAL(Color){ 240, 240, 240, 255 });
                break;
            }
            case OBS_OVERHEAD: {
                // 高懸路障:兩根支柱 + 上方封死面板(下方留空隙供滑行,防止跳過)
                Color postColor = CLITERAL(Color){ 100, 100, 110, 255 };
                float barBottom = ob->y - ob->h * 0.5f;   // 面板底(≈1.1,滑行空隙頂)
                float barTop = ob->y + ob->h * 0.5f;       // 面板頂(≈2.5)
                // 左支柱(地面 -> 面板頂)
                DrawCube((Vector3){ ob->x - ob->w * 0.5f, barTop * 0.5f, ob->z },
                         0.15f, barTop, 0.15f, postColor);
                // 右支柱
                DrawCube((Vector3){ ob->x + ob->w * 0.5f, barTop * 0.5f, ob->z },
                         0.15f, barTop, 0.15f, postColor);
                // 面板(黃,1.1~2.5 上方封死)
                DrawCube((Vector3){ ob->x, ob->y, ob->z }, ob->w, ob->h, ob->d,
                         CLITERAL(Color){ 240, 200, 40, 255 });
                // 面板下緣紅色警示條(標示滑行空隙頂界)
                DrawCube((Vector3){ ob->x, barBottom + 0.08f, ob->z },
                         ob->w + 0.03f, 0.16f, ob->d + 0.03f,
                         CLITERAL(Color){ 220, 60, 60, 255 });
                break;
            }
            case OBS_TRAIN: {
                // 火車主體
                DrawCube((Vector3){ ob->x, ob->y, ob->z }, ob->w, ob->h, ob->d, COL_TRAIN);
                // 車身黃條紋(地鐵風)
                DrawCube((Vector3){ ob->x, ob->y - ob->h * 0.28f, ob->z },
                         ob->w + 0.03f, 0.35f, ob->d * 0.98f,
                         CLITERAL(Color){ 240, 200, 60, 255 });
                // 車頭(前端略尖/深色)
                DrawCube((Vector3){ ob->x, ob->y, ob->z - ob->d * 0.5f },
                         ob->w * 0.9f, ob->h * 0.9f, 1.0f,
                         CLITERAL(Color){ 50, 90, 130, 255 });
                // 車窗(兩側)
                Color winColor = CLITERAL(Color){ 180, 220, 255, 255 };
                for (float wz = ob->z - ob->d * 0.35f; wz < ob->z + ob->d * 0.4f; wz += 2.2f) {
                    DrawCube((Vector3){ ob->x - ob->w * 0.5f - 0.01f, ob->y + 0.4f, wz },
                             0.05f, 0.7f, 1.2f, winColor);
                    DrawCube((Vector3){ ob->x + ob->w * 0.5f + 0.01f, ob->y + 0.4f, wz },
                             0.05f, 0.7f, 1.2f, winColor);
                }
                // 車頂
                DrawCube((Vector3){ ob->x, ob->y + ob->h * 0.5f + 0.05f, ob->z },
                         ob->w * 0.8f, 0.1f, ob->d * 0.9f,
                         CLITERAL(Color){ 90, 90, 100, 255 });
                // 移動中的火車:車頭大燈(朝玩家 +z 方向)
                if (ob->moving) {
                    Color headlight = CLITERAL(Color){ 255, 255, 210, 255 };
                    float fz = ob->z + ob->d * 0.5f + 0.06f;
                    DrawCube((Vector3){ ob->x - ob->w * 0.3f, ob->y - ob->h * 0.25f, fz },
                             0.35f, 0.35f, 0.1f, headlight);
                    DrawCube((Vector3){ ob->x + ob->w * 0.3f, ob->y - ob->h * 0.25f, fz },
                             0.35f, 0.35f, 0.1f, headlight);
                    // 燈光暈
                    Color glow = CLITERAL(Color){ 255, 255, 210, 60 };
                    DrawCube((Vector3){ ob->x, ob->y - ob->h * 0.25f, fz + 0.3f },
                             ob->w * 0.9f, ob->h * 0.5f, 0.5f, glow);
                }
                break;
            }
            case OBS_COMPOSITE: {
                // 全封閉牆面(0~3.8m,高度 > 跳躍頂點 3.58,不可跨越,只能換跑道)
                DrawCube((Vector3){ ob->x, ob->y, ob->z }, ob->w, ob->h, ob->d,
                         CLITERAL(Color){ 90, 90, 100, 255 });
                DrawCube((Vector3){ ob->x, 0.75f, ob->z },
                         ob->w + 0.05f, 0.3f, ob->d + 0.05f,
                         CLITERAL(Color){ 220, 60, 60, 255 });
                DrawCube((Vector3){ ob->x, 1.15f, ob->z },
                         ob->w + 0.05f, 0.3f, ob->d + 0.05f,
                         CLITERAL(Color){ 240, 240, 240, 255 });
                DrawCube((Vector3){ ob->x, ob->y + ob->h * 0.5f - 0.1f, ob->z },
                         ob->w + 0.05f, 0.2f, ob->d + 0.05f,
                         CLITERAL(Color){ 240, 200, 40, 255 });
                break;
            }
            case OBS_RAMP: {
                // 黃色斜坡:階梯式立方體模擬斜面(從 +z 低端爬升到 -z 高端)
                int steps = 5;
                Color rampColor = CLITERAL(Color){ 255, 200, 40, 255 };   // 鮮黃
                Color rampDark  = CLITERAL(Color){ 220, 160, 20, 255 };   // 深黃(側面陰影)
                float stepD = ob->d / steps;
                for (int s = 0; s < steps; s++) {
                    float h = ob->h * (float)(s + 1) / steps;
                    float sz = ob->z + ob->d * 0.5f - (float)s * stepD - stepD * 0.5f;
                    DrawCube((Vector3){ ob->x, h * 0.5f, sz },
                             ob->w, h, stepD, rampColor);
                    // 階梯立面(深黃,增加立體感)
                    DrawCube((Vector3){ ob->x, h * 0.5f, sz + stepD * 0.5f },
                             ob->w, h, 0.06f, rampDark);
                }
                // 斜坡頂端平台(與車頂同高)
                DrawCube((Vector3){ ob->x, ob->h + 0.03f, ob->z - ob->d * 0.5f + 0.3f },
                         ob->w, 0.06f, 0.6f,
                         CLITERAL(Color){ 240, 240, 240, 255 });
                break;
            }
        }
    }
}

// 取得碰撞盒(斜坡不列入:可站立,不致命)
// types 可為 NULL;非 NULL 時同時輸出類型
int ObstaclesGetColliders(const Obstacles *o, Rectangle3D *array, int maxCount,
                          float playerZ, ObstacleType *types) {
    (void)playerZ;
    int count = 0;
    for (int i = 0; i < 48 && count < maxCount; i++) {
        const Obstacle *ob = &o->pool[i];
        if (!ob->active) continue;
        if (ob->type == OBS_RAMP) continue;   // 斜坡無致命碰撞
        // 只回傳附近的(效能優化)
        if (ob->z > playerZ + RECYCLE_BEHIND || ob->z < playerZ - 30.0f) continue;

        array[count].x = ob->x;
        array[count].y = ob->y;
        array[count].z = ob->z;
        array[count].w = ob->w;
        array[count].h = ob->h;
        array[count].d = ob->d;
        if (types) types[count] = ob->type;
        count++;
    }
    return count;
}

// 取得移動中火車的碰撞盒(擦撞偵測用)
int ObstaclesGetMovingColliders(const Obstacles *o, Rectangle3D *array, int maxCount, float playerZ) {
    int count = 0;
    for (int i = 0; i < 48 && count < maxCount; i++) {
        const Obstacle *ob = &o->pool[i];
        if (!ob->active || !ob->moving) continue;
        if (ob->z > playerZ + RECYCLE_BEHIND || ob->z < playerZ - 30.0f) continue;

        array[count].x = ob->x;
        array[count].y = ob->y;
        array[count].z = ob->z;
        array[count].w = ob->w;
        array[count].h = ob->h;
        array[count].d = ob->d;
        count++;
    }
    return count;
}

// 計算腳下支撐高度
// 斜坡:依 z 位置插值(底 0 -> 頂 RAMP_HEIGHT)
// 車頂:玩家在火車 z 範圍內且腳下高度已達車頂 -> RAMP_HEIGHT
float ObstaclesGetSupportY(const Obstacles *o, float x, float z, float playerY, bool *onRampOrRoof) {
    float support = 0.0f;
    bool onSomething = false;

    for (int i = 0; i < 48; i++) {
        const Obstacle *ob = &o->pool[i];
        if (!ob->active) continue;

        if (ob->type == OBS_RAMP) {
            // 斜坡範圍(x + z)內:依 z 插值高度
            if (fabsf(x - ob->x) < ob->w * 0.5f + 0.3f &&
                z >= ob->z - ob->d * 0.5f && z <= ob->z + ob->d * 0.5f) {
                // t=0 在 +z 底端, t=1 在 -z 頂端
                float t = (ob->z + ob->d * 0.5f - z) / ob->d;
                float h = t * ob->h;
                if (h > support) { support = h; onSomething = true; }
            }
        } else if (ob->type == OBS_TRAIN) {
            // 車頂:玩家腳下高度已達車頂(容差內)才視為站在車頂
            if (fabsf(x - ob->x) < ob->w * 0.5f &&
                z >= ob->z - ob->d * 0.5f - 0.3f && z <= ob->z + ob->d * 0.5f + 0.3f &&
                playerY >= RAMP_HEIGHT - ROOF_TOLERANCE) {
                if (RAMP_HEIGHT > support) { support = RAMP_HEIGHT; onSomething = true; }
            }
        }
    }

    if (onRampOrRoof) *onRampOrRoof = onSomething;
    return support;
}

// ===== 金幣配合查詢 =====

int ObstaclesQueryNearby(const Obstacles *o, float z, float rangeZ,
                         ObstacleInfo *out, int maxOut) {
    int count = 0;
    for (int i = 0; i < 48 && count < maxOut; i++) {
        const Obstacle *ob = &o->pool[i];
        if (!ob->active) continue;
        // z 在 [z - rangeZ, z + rangeZ] 範圍內
        if (ob->z < z - rangeZ || ob->z > z + rangeZ) continue;
        out[count].type = ob->type;
        out[count].x = ob->x;
        out[count].z = ob->z;
        out[count].w = ob->w;
        out[count].d = ob->d;
        out[count].lane = ob->lane;
        out[count].moving = ob->moving;
        count++;
    }
    return count;
}

bool ObstaclesLaneBlocked(const Obstacles *o, float z, float rangeZ, int lane) {
    float lx = LaneX(lane);
    for (int i = 0; i < 48; i++) {
        const Obstacle *ob = &o->pool[i];
        if (!ob->active) continue;
        if (ob->type == OBS_RAMP) continue;  // 斜坡不算阻擋
        // 檢查 z 範圍
        if (ob->z < z - rangeZ || ob->z > z + rangeZ) continue;
        // 檢查跑道(x 重疊)
        if (fabsf(ob->x - lx) < (ob->w + LANE_WIDTH) * 0.5f) return true;
    }
    return false;
}