// items.c - 金幣與道具實作
#include "items.h"
#include <stdlib.h>
#include <math.h>

#define MAGNET_RADIUS   4.5f
#define POWERUP_DURATION 8.0f

// 初始化
void ItemsInit(Items *it) {
    for (int i = 0; i < 80; i++) {
        it->coins[i].active = false;
        it->coins[i].collected = false;
    }
    it->cursorZ = -20.0f;
    it->nextInterval = 10.0f;
    it->magnetTimer = 0;
    it->multiplierTimer = 0;
}

// 找可用金幣
static Coin *FindFreeCoin(Items *it) {
    for (int i = 0; i < 80; i++) {
        if (!it->coins[i].active) return &it->coins[i];
    }
    return NULL;
}

// 放一個金幣
static void PlaceCoin(Coin *c, float x, float y, float z) {
    c->x = x; c->y = y; c->z = z;
    c->active = true;
    c->collected = false;
    c->rotY = 0;
    c->isPowerUp = false;
    c->power = POWERUP_NONE;
}

// 放一個道具
static void PlacePowerUp(Coin *c, float x, float y, float z, PowerUpType type) {
    c->x = x; c->y = y; c->z = z;
    c->active = true;
    c->collected = false;
    c->rotY = 0;
    c->isPowerUp = true;
    c->power = type;
}

// 生成一排金幣(直線或弧線)
static void SpawnCoinRow(Items *it, float z) {
    int lane = GetRandomValue(0, 2);
    float x = LaneX(lane);

    // 決定形狀:直線(6~10 顆)、弧線(越過障礙)、高空列(噴射背包飛行時收集)
    int shape = GetRandomValue(0, 3);

    if (shape == 3) {
        // 車頂高度金幣列:懸在火車車頂上方,跳躍即可收集(不會飄在空中天際)
        int n = GetRandomValue(6, 10);
        for (int i = 0; i < n; i++) {
            Coin *c = FindFreeCoin(it);
            if (!c) return;
            PlaceCoin(c, x, RAMP_HEIGHT + 0.8f, z - (float)i * 1.8f);
        }
    } else if (shape == 1) {
        // 弧線:中間高(模擬跳躍收集)
        int n = GetRandomValue(5, 8);
        for (int i = 0; i < n; i++) {
            Coin *c = FindFreeCoin(it);
            if (!c) return;
            float t = (float)i / (n - 1);              // 0~1
            float cz = z - (float)i * 1.6f;            // 往前散開
            float cy = 0.8f + sinf(t * 3.14159f) * 2.2f; // 弧線高度
            PlaceCoin(c, x, cy, cz);
        }
    } else {
        // 直線
        int n = GetRandomValue(5, 9);
        for (int i = 0; i < n; i++) {
            Coin *c = FindFreeCoin(it);
            if (!c) return;
            PlaceCoin(c, x, 0.9f, z - (float)i * 1.6f);
        }
    }

    // 小機率在末端放道具(五種道具平均分配)
    if (GetRandomValue(0, 100) < 12) {
        Coin *c = FindFreeCoin(it);
        if (c) {
            int pr = GetRandomValue(0, 19);
            PowerUpType p;
            if (pr < 4)       p = POWERUP_MULTIPLIER;
            else if (pr < 8)  p = POWERUP_MAGNET;
            else if (pr < 12) p = POWERUP_JETPACK;
            else if (pr < 16) p = POWERUP_SNEAKERS;
            else              p = POWERUP_HOVERBOARD;
            // 道具放高風險路線:靠近火車/障礙的跑道(由呼叫端決定跑道,這裡沿用金幣跑道)
            PlacePowerUp(c, x, 1.2f, z - 8.0f, p);
        }
    }
}

// 更新
void ItemsUpdate(Items *it, float playerZ, float playerX, float dt, float playerSpeed) {
    // 生成(間距隨速度等比例拉長,與障礙物同步)
    float speedRatio = playerSpeed / BASE_SPEED;
    if (speedRatio < 1.0f) speedRatio = 1.0f;
    int guard = 0;
    while (it->cursorZ > playerZ - SPAWN_AHEAD && guard < 20) {
        SpawnCoinRow(it, it->cursorZ);
        it->cursorZ -= it->nextInterval;
        it->nextInterval = (8.0f + (float)GetRandomValue(0, 60) / 10.0f) * speedRatio;
        guard++;
    }

    // 回收 + 旋轉 + 磁鐵吸附
    for (int i = 0; i < 80; i++) {
        Coin *c = &it->coins[i];
        if (!c->active || c->collected) continue;

        c->rotY += dt * 4.0f;  // 旋轉

        // 磁鐵吸附:範圍內的金幣直接收集
        if (it->magnetTimer > 0 && !c->isPowerUp) {
            float dx = c->x - playerX;
            float dz = c->z - playerZ;
            float dist = sqrtf(dx * dx + dz * dz);
            if (dist < MAGNET_RADIUS) {
                c->collected = true;
                c->active = false;
            }
        }

        // 回收
        if (c->z > playerZ + RECYCLE_BEHIND) {
            c->active = false;
            c->collected = false;
        }
    }

    // 道具效果計時
    if (it->magnetTimer > 0) it->magnetTimer -= dt;
    if (it->multiplierTimer > 0) it->multiplierTimer -= dt;
}

// 收集偵測
int ItemsCollect(Items *it, Rectangle3D playerBounds, int *collectedCoins, PowerUpType *triggeredPower) {
    *collectedCoins = 0;
    *triggeredPower = POWERUP_NONE;

    for (int i = 0; i < 80; i++) {
        Coin *c = &it->coins[i];
        if (!c->active || c->collected) continue;

        // 簡化碰撞:用金幣位置與玩家 bounds 重疊判斷
        Rectangle3D coinBox = { c->x, c->y, c->z, 0.8f, 0.8f, 0.8f };
        if (CheckCollision3D(playerBounds, coinBox)) {
            c->collected = true;
            c->active = false;

            if (c->isPowerUp) {
                *triggeredPower = c->power;
                if (c->power == POWERUP_MAGNET) it->magnetTimer = POWERUP_DURATION;
                if (c->power == POWERUP_MULTIPLIER) it->multiplierTimer = POWERUP_DURATION;
            } else {
                (*collectedCoins)++;
            }
        }
    }
    return *collectedCoins;
}

// 繪製
void ItemsDraw(const Items *it, float playerZ) {
    for (int i = 0; i < 80; i++) {
        const Coin *c = &it->coins[i];
        if (!c->active || c->collected) continue;
        if (c->z > playerZ + RECYCLE_BEHIND || c->z < playerZ - SPAWN_AHEAD - 10.0f) continue;

        if (c->isPowerUp) {
            // 道具:發光球體(磁鐵紅/倍率綠/噴射背包橘/跑鞋紅/滑板青)
            Color pc;
            if (c->power == POWERUP_MAGNET)       pc = CLITERAL(Color){ 220, 60, 60, 255 };
            else if (c->power == POWERUP_JETPACK) pc = CLITERAL(Color){ 255, 140, 40, 255 };
            else if (c->power == POWERUP_SNEAKERS) pc = CLITERAL(Color){ 255, 80, 120, 255 };
            else if (c->power == POWERUP_HOVERBOARD) pc = CLITERAL(Color){ 60, 220, 255, 255 };
            else                                  pc = CLITERAL(Color){ 120, 220, 120, 255 };
            DrawSphere((Vector3){ c->x, c->y, c->z }, 0.45f, pc);
            // 外圈光暈
            DrawSphere((Vector3){ c->x, c->y, c->z }, 0.6f,
                       CLITERAL(Color){ pc.r, pc.g, pc.b, 60 });
            // 道具圖示(依類型)
            if (c->power == POWERUP_JETPACK) {
                // 簡化噴射背包:兩個小圓柱
                DrawCube((Vector3){ c->x - 0.15f, c->y, c->z }, 0.12f, 0.4f, 0.12f,
                         CLITERAL(Color){ 240, 240, 240, 255 });
                DrawCube((Vector3){ c->x + 0.15f, c->y, c->z }, 0.12f, 0.4f, 0.12f,
                         CLITERAL(Color){ 240, 240, 240, 255 });
            } else if (c->power == POWERUP_SNEAKERS) {
                // 跑鞋:紅色鞋子圖示
                DrawCube((Vector3){ c->x, c->y - 0.1f, c->z }, 0.4f, 0.16f, 0.55f,
                         CLITERAL(Color){ 255, 60, 60, 255 });
                DrawCube((Vector3){ c->x, c->y + 0.08f, c->z - 0.12f }, 0.3f, 0.2f, 0.3f,
                         CLITERAL(Color){ 255, 255, 255, 255 });
            } else if (c->power == POWERUP_HOVERBOARD) {
                // 滑板:青色板子
                DrawCube((Vector3){ c->x, c->y - 0.15f, c->z }, 0.55f, 0.1f, 0.8f,
                         CLITERAL(Color){ 60, 220, 255, 255 });
            }
        } else {
            // 金幣:用旋轉的圓片模擬(扁平立方體)
            Color gold = COL_COIN;
            DrawCube((Vector3){ c->x, c->y, c->z }, 0.5f, 0.5f, 0.1f, gold);
            // 用 sin 調整厚度模擬旋轉
            float thick = fabsf(sinf(c->rotY)) * 0.4f + 0.1f;
            DrawCube((Vector3){ c->x, c->y, c->z }, 0.5f, 0.5f, thick,
                     CLITERAL(Color){ 255, 230, 100, 255 });
        }
    }
}

// 道具狀態查詢
bool ItemsHasMagnet(const Items *it) {
    return it->magnetTimer > 0;
}
bool ItemsHasMultiplier(const Items *it) {
    return it->multiplierTimer > 0;
}