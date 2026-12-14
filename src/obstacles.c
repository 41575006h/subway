// obstacles.c - 障礙物實作
#include "obstacles.h"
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
    ob->y = 0.5f;             // 中心高度
    ob->z = z;
    ob->w = LANE_WIDTH * 0.8f;
    ob->h = 1.0f;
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
    ob->y = 1.3f;             // 橫桿中心(底約 1.1,站立會撞到,滑行可過)
    ob->z = z;
    ob->w = LANE_WIDTH * 0.9f;
    ob->h = 0.4f;
    ob->d = 0.4f;
    ob->active = true;
    ob->moving = false;
    ob->moveSpeed = 0;
}

// 設定雙層複合路障(下層柵欄+上層門框,0~2.5m 無空隙,只能換跑道)
static void SetComposite(Obstacle *ob, float z, int lane) {
    ob->type = OBS_COMPOSITE;
    ob->lane = lane;
    ob->x = LaneX(lane);
    ob->y = 1.25f;             // 中心高度(0~2.5)
    ob->z = z;
    ob->w = LANE_WIDTH * 0.9f;
    ob->h = 2.5f;
    ob->d = 0.6f;
    ob->active = true;
    ob->moving = false;
    ob->moveSpeed = 0;
}

// 設定一台火車(換跑道閃避)
static void SetTrain(Obstacle *ob, float z, int lane) {
    ob->type = OBS_TRAIN;
    ob->lane = lane;
    ob->x = LaneX(lane);
    ob->y = 1.4f;
    ob->z = z;
    ob->w = LANE_WIDTH * 0.9f;
    ob->h = 2.8f;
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
            SetComposite(ob, z, lane);        // 15% 雙層複合路障(只能換道)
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
        SpawnRow(o, o->cursorZ);
        o->cursorZ -= o->nextInterval;
        // 隨機間距 12~20,依速度比例拉長
        o->nextInterval = (12.0f + (float)GetRandomValue(0, 80) / 10.0f) * speedRatio;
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
                // 橫桿:兩根支柱 + 橫桿
                Color postColor = CLITERAL(Color){ 100, 100, 110, 255 };
                float postH = ob->y + ob->h * 0.5f;  // 支柱高度(到地面)
                // 左支柱
                DrawCube((Vector3){ ob->x - ob->w * 0.5f, postH * 0.5f, ob->z },
                         0.15f, postH, 0.15f, postColor);
                // 右支柱
                DrawCube((Vector3){ ob->x + ob->w * 0.5f, postH * 0.5f, ob->z },
                         0.15f, postH, 0.15f, postColor);
                // 橫桿(黃黑)
                DrawCube((Vector3){ ob->x, ob->y, ob->z }, ob->w, ob->h, ob->d,
                         CLITERAL(Color){ 240, 200, 40, 255 });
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
                // 雙層複合路障:下層紅白柵欄 + 上層門框橫板(0~2.5m 無空隙)
                // 下層:紅白條紋柵欄(0~1.0)
                DrawCube((Vector3){ ob->x, 0.5f, ob->z }, ob->w, 1.0f, ob->d, COL_OBSTACLE);
                DrawCube((Vector3){ ob->x, 0.75f, ob->z },
                         ob->w + 0.05f, 0.25f, ob->d + 0.05f,
                         CLITERAL(Color){ 240, 240, 240, 255 });
                // 上層:門框立柱 + 橫板(1.1~2.5)
                Color frame = CLITERAL(Color){ 240, 200, 40, 255 };
                DrawCube((Vector3){ ob->x - ob->w * 0.5f, 1.8f, ob->z },
                         0.15f, 1.4f, 0.15f, frame);
                DrawCube((Vector3){ ob->x + ob->w * 0.5f, 1.8f, ob->z },
                         0.15f, 1.4f, 0.15f, frame);
                DrawCube((Vector3){ ob->x, 2.25f, ob->z }, ob->w, 0.5f, ob->d,
                         CLITERAL(Color){ 240, 200, 40, 255 });
                // 上層紅白警示條
                DrawCube((Vector3){ ob->x, 2.25f, ob->z },
                         ob->w + 0.05f, 0.18f, ob->d + 0.05f,
                         CLITERAL(Color){ 220, 60, 60, 255 });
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