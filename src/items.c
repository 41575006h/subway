// items.c - 金幣與道具實作
#include "items.h"
#include "world.h"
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

// 在安全跑道中隨機選一個(未被障礙擋住、也未被隧道分隔牆擋住)
static int PickSafeLane(const Obstacles *obs, float z, float rangeZ) {
    int safeLanes[3];
    int safeCount = 0;
    for (int i = 0; i < 3; i++) {
        if (!ObstaclesLaneBlocked(obs, z, rangeZ, i) &&
            !WorldLaneBlockedByTunnel(z, i)) {
            safeLanes[safeCount++] = i;
        }
    }
    if (safeCount == 0) return GetRandomValue(0, 2);  // 全擋住(理論上不會)
    return safeLanes[GetRandomValue(0, safeCount - 1)];
}

// 生成一排金幣(配合障礙物)
// 策略:
//   - 火車跑道 → 車頂上方放金幣(鼓勵走斜坡)
//   - 路障跑道 → 弧線金幣(鼓勵跳躍)
//   - 橫桿跑道 → 低空金幣(鼓勵滑行)
//   - 安全跑道 → 直線金幣(引導路線)
static void SpawnCoinRow(Items *it, const Obstacles *obs, float z) {
    // 查詢 z 附近的障礙物
    ObstacleInfo nearby[8];
    int nearCount = ObstaclesQueryNearby(obs, z, 10.0f, nearby, 8);

    // 決定生成策略
    // 1. 如果有火車在附近 → 車頂金幣列
    // 2. 如果有路障 → 弧線金幣
    // 3. 否則 → 安全跑道直線金幣

    int strategy = 0;  // 0=直線, 1=弧線, 2=車頂, 3=低空
    int targetLane = -1;

    for (int i = 0; i < nearCount; i++) {
        if (nearby[i].type == OBS_TRAIN && !nearby[i].moving) {
            // 靜止火車:車頂放金幣
            strategy = 2;
            targetLane = nearby[i].lane;
            break;
        }
    }

    if (strategy == 0) {
        for (int i = 0; i < nearCount; i++) {
            if (nearby[i].type == OBS_BARRIER) {
                strategy = 1;  // 弧線(跳過路障)
                targetLane = nearby[i].lane;
                break;
            }
            if (nearby[i].type == OBS_OVERHEAD) {
                strategy = 3;  // 低空(滑行通過)
                targetLane = nearby[i].lane;
                break;
            }
        }
    }

    // 如果沒有特定策略,選安全跑道放直線
    if (strategy == 0 || targetLane < 0) {
        targetLane = PickSafeLane(obs, z, 10.0f);
        strategy = 0;
    }

    float x = LaneX(targetLane);

    if (strategy == 2) {
        // 車頂金幣列:沿火車 z 範圍放置
        int n = GetRandomValue(5, 8);
        for (int i = 0; i < n; i++) {
            Coin *c = FindFreeCoin(it);
            if (!c) return;
            float cz = z + 5.0f - (float)i * 1.6f;  // 覆蓋火車全長(斜坡端->車尾)
            PlaceCoin(c, x, RAMP_HEIGHT + 0.9f, cz);
        }
    } else if (strategy == 1) {
        // 弧線金幣:模擬跳躍軌跡越過路障
        int n = GetRandomValue(5, 8);
        for (int i = 0; i < n; i++) {
            Coin *c = FindFreeCoin(it);
            if (!c) return;
            float t = (float)i / (n - 1);
            float cz = z + 4.0f - t * 8.0f;  // 弧線以路障為中心(起跳->越過->落地)
            float cy = 0.8f + sinf(t * 3.14159f) * 2.5f;  // 弧線最高約 3.3
            PlaceCoin(c, x, cy, cz);
        }
    } else if (strategy == 3) {
        // 低空金幣:滑行高度(0.5~0.7),引導玩家滑行通過橫桿
        int n = GetRandomValue(4, 7);
        for (int i = 0; i < n; i++) {
            Coin *c = FindFreeCoin(it);
            if (!c) return;
            float cz = z + 3.0f - (float)i * 1.5f;  // 低空金幣以橫桿為中心
            PlaceCoin(c, x, 0.6f, cz);
        }
    } else {
        // 直線金幣:安全跑道
        int n = GetRandomValue(5, 9);
        for (int i = 0; i < n; i++) {
            Coin *c = FindFreeCoin(it);
            if (!c) return;
            PlaceCoin(c, x, 0.9f, z - (float)i * 1.6f);
        }
    }

    // 小機率在末端放道具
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
            // 道具放在安全跑道
            int pLane = PickSafeLane(obs, z - 8.0f, 5.0f);
            PlacePowerUp(c, LaneX(pLane), 1.2f, z - 8.0f, p);
        }
    }
}

// 更新
void ItemsUpdate(Items *it, const Obstacles *obs, float playerZ, float playerX, float dt, float playerSpeed) {
    // 生成(間距隨速度等比例拉長,與障礙物同步)
    float speedRatio = playerSpeed / BASE_SPEED;
    if (speedRatio < 1.0f) speedRatio = 1.0f;
    int guard = 0;
    while (it->cursorZ > playerZ - SPAWN_AHEAD && guard < 20) {
        // 游標在隧道內 -> 跳過隧道(隧道內不生成金幣)
        float exitZ = WorldTunnelExit(it->cursorZ);
        if (exitZ < it->cursorZ) {
            it->cursorZ = exitZ - 10.0f;
            guard++;
            continue;
        }
        // 錨定到游標前方最近的障礙物列(金幣引導必須綁定實際障礙物)
        ObstacleInfo nearby[8];
        int n = ObstaclesQueryNearby(obs, it->cursorZ, 16.0f, nearby, 8);
        float anchorZ = it->cursorZ;
        float bestDist = 1e9f;
        for (int i = 0; i < n; i++) {
            float oz = nearby[i].z;
            if (oz > it->cursorZ + 2.0f) continue;   // 跳過游標後方(已通過)的障礙
            if (nearby[i].type == OBS_RAMP) oz -= 9.5f;  // 斜坡 -> 對應火車中心
            float d = fabsf(oz - it->cursorZ);
            if (d < bestDist) { bestDist = d; anchorZ = oz; }
        }

        if (bestDist < 16.0f) {
            SpawnCoinRow(it, obs, anchorZ);
            it->cursorZ = anchorZ - 14.0f;  // 游標跳過這一列金幣
        } else {
            SpawnCoinRow(it, obs, it->cursorZ);
            it->cursorZ -= it->nextInterval;
        }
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
// ---- 道具圖示(依類型,浮在能量球前方,一眼認出是哪種道具) ----
static void DrawPowerUpIcon(PowerUpType type, Vector3 pos, Color pc) {
    Color white = CLITERAL(Color){ 245, 245, 245, 255 };
    switch (type) {
        case POWERUP_MAGNET:
            // 磁鐵:U 形(三根長方體)＋白色兩極
            DrawCube((Vector3){ pos.x - 0.30f, pos.y + 0.16f, pos.z }, 0.20f, 0.56f, 0.20f, pc);
            DrawCube((Vector3){ pos.x + 0.30f, pos.y + 0.16f, pos.z }, 0.20f, 0.56f, 0.20f, pc);
            DrawCube((Vector3){ pos.x, pos.y - 0.16f, pos.z }, 0.80f, 0.20f, 0.20f, pc);
            DrawCube((Vector3){ pos.x - 0.30f, pos.y + 0.52f, pos.z }, 0.20f, 0.16f, 0.20f, white);
            DrawCube((Vector3){ pos.x + 0.30f, pos.y + 0.52f, pos.z }, 0.20f, 0.16f, 0.20f, white);
            break;
        case POWERUP_MULTIPLIER: {
            // 倍率:"x2"——白色小方塊拼出 X 與 2
            float s = 0.15f;
            // X(四個小方塊對角排列)
            DrawCube((Vector3){ pos.x - 0.45f, pos.y + 0.19f, pos.z }, s, s, s, white);
            DrawCube((Vector3){ pos.x - 0.30f, pos.y + 0.05f, pos.z }, s, s, s, white);
            DrawCube((Vector3){ pos.x - 0.30f, pos.y + 0.34f, pos.z }, s, s, s, white);
            DrawCube((Vector3){ pos.x - 0.45f, pos.y + 0.48f, pos.z }, s, s, s, white);
            // 2(上橫、右上、中橫、左下、下橫)
            DrawCube((Vector3){ pos.x + 0.19f, pos.y + 0.48f, pos.z }, 0.48f, s, s, white);
            DrawCube((Vector3){ pos.x + 0.38f, pos.y + 0.34f, pos.z }, s, s, s, white);
            DrawCube((Vector3){ pos.x + 0.19f, pos.y + 0.19f, pos.z }, 0.48f, s, s, white);
            DrawCube((Vector3){ pos.x, pos.y + 0.05f, pos.z }, s, s, s, white);
            DrawCube((Vector3){ pos.x + 0.19f, pos.y - 0.10f, pos.z }, 0.48f, s, s, white);
            break;
        }
        case POWERUP_JETPACK:
            // 噴射背包:雙引擎＋橘色火焰
            DrawCube((Vector3){ pos.x - 0.22f, pos.y + 0.12f, pos.z }, 0.22f, 0.56f, 0.22f, white);
            DrawCube((Vector3){ pos.x + 0.22f, pos.y + 0.12f, pos.z }, 0.22f, 0.56f, 0.22f, white);
            DrawCube((Vector3){ pos.x - 0.22f, pos.y - 0.26f, pos.z }, 0.16f, 0.22f, 0.16f,
                     CLITERAL(Color){ 255, 160, 40, 255 });
            DrawCube((Vector3){ pos.x + 0.22f, pos.y - 0.26f, pos.z }, 0.16f, 0.22f, 0.16f,
                     CLITERAL(Color){ 255, 160, 40, 255 });
            break;
        case POWERUP_SNEAKERS:
            // 跑鞋:紅色鞋身＋白色鞋底鞋頭
            DrawCube((Vector3){ pos.x, pos.y - 0.16f, pos.z }, 0.70f, 0.16f, 0.90f, white);
            DrawCube((Vector3){ pos.x, pos.y + 0.04f, pos.z - 0.08f }, 0.64f, 0.26f, 0.70f, pc);
            DrawCube((Vector3){ pos.x, pos.y + 0.20f, pos.z + 0.16f }, 0.48f, 0.22f, 0.32f, white);
            break;
        case POWERUP_HOVERBOARD:
            // 滑板:青色板面＋板底光暈
            DrawCube((Vector3){ pos.x, pos.y + 0.02f, pos.z }, 0.90f, 0.14f, 1.28f, pc);
            DrawCube((Vector3){ pos.x, pos.y - 0.12f, pos.z }, 1.05f, 0.08f, 1.48f,
                     CLITERAL(Color){ pc.r, pc.g, pc.b, 90 });
            break;
        default:
            break;
    }
}

// ---- 道具特效:脈動能量球＋垂直光柱＋地面光環＋環繞火花＋類型圖示 ----
static void DrawPowerUp(const Coin *c, float t) {
    Color pc;
    if (c->power == POWERUP_MAGNET)        pc = CLITERAL(Color){ 220, 60, 60, 255 };
    else if (c->power == POWERUP_JETPACK)  pc = CLITERAL(Color){ 255, 140, 40, 255 };
    else if (c->power == POWERUP_SNEAKERS) pc = CLITERAL(Color){ 255, 80, 120, 255 };
    else if (c->power == POWERUP_HOVERBOARD) pc = CLITERAL(Color){ 60, 220, 255, 255 };
    else                                   pc = CLITERAL(Color){ 120, 220, 120, 255 };

    float phase = c->z * 0.7f;                       // 每顆道具相位不同,不會整齊劃一
    float pulse = 0.5f + 0.5f * sinf(t * 5.0f + phase);
    float bob   = sinf(t * 2.2f + phase) * 0.12f;    // 上下浮動
    float y = c->y + bob;
    Vector3 center = { c->x, y, c->z };

    // 1) 垂直光柱:從地面延伸到道具上方,遠處也看得到
    float beamH = y + 1.4f;
    DrawCube((Vector3){ c->x, beamH * 0.5f, c->z }, 0.55f, beamH, 0.55f,
             CLITERAL(Color){ pc.r, pc.g, pc.b, 30 });
    DrawCube((Vector3){ c->x, beamH * 0.5f, c->z }, 0.22f, beamH, 0.22f,
             CLITERAL(Color){ pc.r, pc.g, pc.b, 55 });

    // 2) 地面光環:脈動光盤＋旋轉光點
    float ringR = 0.75f + 0.25f * pulse;
    DrawCircle3D((Vector3){ c->x, 0.03f, c->z }, ringR,
                 (Vector3){ 1, 0, 0 }, 90.0f,
                 CLITERAL(Color){ pc.r, pc.g, pc.b, 60 });
    for (int k = 0; k < 12; k++) {
        float a = (float)k / 12.0f * 2.0f * PI + t * 1.6f + phase;
        DrawCube((Vector3){ c->x + cosf(a) * ringR, 0.06f, c->z + sinf(a) * ringR },
                 0.12f, 0.05f, 0.12f,
                 CLITERAL(Color){ pc.r, pc.g, pc.b, 200 });
    }

    // 3) 能量球:脈動半徑＋雙層光暈
    float r = 0.42f + 0.06f * pulse;
    DrawSphere(center, r, pc);
    DrawSphere(center, r + 0.18f, CLITERAL(Color){ pc.r, pc.g, pc.b, 60 });
    DrawSphere(center, r + 0.34f, CLITERAL(Color){ pc.r, pc.g, pc.b, 25 });

    // 4) 環繞火花:三顆白色小球繞著能量球轉
    for (int k = 0; k < 3; k++) {
        float a = t * 3.2f + k * 2.094f + phase;
        float orbR = r + 0.34f;
        DrawSphere((Vector3){ c->x + cosf(a) * orbR,
                              y + sinf(a * 2.0f) * 0.18f,
                              c->z + sinf(a) * orbR },
                   0.07f, CLITERAL(Color){ 255, 255, 255, 220 });
    }

    // 5) 類型圖示:浮在能量球前方(面向鏡頭),一眼認出是哪種道具
    Vector3 iconPos = { c->x, y + 0.05f, c->z + 0.95f };
    DrawCircle3D((Vector3){ c->x, y + 0.05f, c->z + 0.93f }, 0.72f,
                 (Vector3){ 0, 0, 1 }, 90.0f,
                 CLITERAL(Color){ pc.r, pc.g, pc.b, 255 });
    DrawCircle3D(iconPos, 0.60f, (Vector3){ 0, 0, 1 }, 90.0f,
                 CLITERAL(Color){ 25, 25, 40, 235 });
    DrawPowerUpIcon(c->power, iconPos, pc);
}

void ItemsDraw(const Items *it, float playerZ) {
    float t = GetTime();
    for (int i = 0; i < 80; i++) {
        const Coin *c = &it->coins[i];
        if (!c->active || c->collected) continue;
        if (c->z > playerZ + RECYCLE_BEHIND || c->z < playerZ - SPAWN_AHEAD - 10.0f) continue;

        if (c->isPowerUp) {
            DrawPowerUp(c, t);
        } else {
            // 金幣:旋轉圓片模擬
            Color gold = COL_COIN;
            DrawCube((Vector3){ c->x, c->y, c->z }, 0.5f, 0.5f, 0.1f, gold);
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