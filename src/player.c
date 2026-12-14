// player.c - 玩家角色實作
#include "player.h"
#include <math.h>

// 初始化玩家
void PlayerInit(Player *p) {
    p->x = LANE_X_1;
    p->y = 0.0f;
    p->z = 0.0f;
    p->lane = 1;
    p->targetX = LANE_X_1;
    p->velY = 0.0f;
    p->grounded = true;
    p->state = P_STATE_RUN;
    p->slideTimer = 0.0f;
    p->jetpack = false;
    p->jetpackTimer = 0.0f;
    p->sneakers = false;
    p->sneakerTimer = 0.0f;
    p->hoverboard = false;
    p->hoverboardTimer = 0.0f;
    p->runAnim = 0.0f;
    p->limbSwing = 0.0f;
    p->coins = 0;
    p->distance = 0.0f;
    p->speed = BASE_SPEED;
    p->score = 0.0f;
    p->multiplier = 1.0f;
}

// 處理輸入(鍵盤 + 觸控滑動手勢)
bool PlayerHandleInput(Player *p) {
    bool acted = false;

    // --- 鍵盤:左右換跑道 ---
    bool left  = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A);
    bool right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D);

    // --- 觸控:滑動手勢 ---
    if (IsGestureDetected(GESTURE_SWIPE_LEFT) || IsGestureDetected(GESTURE_SWIPE_RIGHT)) {
        int g = GetGestureDetected();
        if (g == GESTURE_SWIPE_LEFT)  left = true;
        if (g == GESTURE_SWIPE_RIGHT) right = true;
    }

    if (left)  { if (p->lane > 0) { p->lane--; acted = true; } }
    if (right) { if (p->lane < LANE_COUNT - 1) { p->lane++; acted = true; } }
    p->targetX = LaneX(p->lane);

    // --- 跳躍:鍵盤(上/空白/W)或觸控上滑/輕點(只在著地時) ---
    bool jump = (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_W));
    if (IsGestureDetected(GESTURE_SWIPE_UP) || IsGestureDetected(GESTURE_TAP)) {
        int g = GetGestureDetected();
        if (g == GESTURE_SWIPE_UP || g == GESTURE_TAP) jump = true;
    }
    if (jump && p->grounded && !p->jetpack) {
        // 超級跑鞋:跳更高
        p->velY = JUMP_SPEED * (p->sneakers ? SNEAKER_JUMP_MULT : 1.0f);
        p->grounded = false;
        p->state = P_STATE_JUMP;
        acted = true;
    }

    // --- 滑行:鍵盤(下/S)或觸控下滑 ---
    bool slide = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    if (IsGestureDetected(GESTURE_SWIPE_DOWN)) {
        slide = true;
    }
    if (slide && !p->grounded && !p->jetpack && p->state != P_STATE_FALL) {
        // 跳躍中按下滑行 -> 快速下墜
        p->velY = -FAST_FALL_SPEED;
        p->state = P_STATE_FALL;
        acted = true;
    } else if (slide && p->grounded && !p->jetpack) {
        p->state = P_STATE_SLIDE;
        p->slideTimer = SLIDE_TIME;
        acted = true;
    }

    return acted;
}

// 更新玩家
// supportY: 腳下可站立高度(0=地面,斜坡/車頂=該高度)
void PlayerUpdate(Player *p, float dt, float speed, float supportY) {
    // 水平平滑移動到目標跑道
    float dx = p->targetX - p->x;
    if (fabsf(dx) > 0.01f) {
        p->x += dx * LANE_SWITCH_SPEED * dt;
    } else {
        p->x = p->targetX;
    }

    if (p->jetpack) {
        // === 噴射背包:爬升到飛行高度,無重力 ===
        if (p->y < JETPACK_HEIGHT) {
            p->y += JETPACK_CLIMB * dt;
            if (p->y > JETPACK_HEIGHT) p->y = JETPACK_HEIGHT;
        }
        p->velY = 0.0f;
        p->grounded = false;
        p->state = P_STATE_FLY;
    } else {
        // === 一般物理(跳躍/重力/斜坡/車頂) ===
        if (!p->grounded) {
            // 空中:重力
            p->velY -= GRAVITY * dt;
            p->y += p->velY * dt;

            // 落下時著陸在支撐面上(地面/斜坡/車頂)
            if (p->velY <= 0.0f && p->y <= supportY) {
                p->y = supportY;
                p->velY = 0.0f;
                p->grounded = true;
                p->state = P_STATE_RUN;
            }
        } else {
            // 著地:跟隨支撐面高度
            if (supportY > p->y + 0.01f) {
                // 走上斜坡(自動爬升)
                p->y = supportY;
            } else if (supportY < p->y - 0.05f) {
                // 走出車頂/斜坡邊緣 -> 開始下落
                p->grounded = false;
                p->velY = 0.0f;
                p->state = P_STATE_FALL;
            } else {
                p->y = supportY;
            }
        }
    }

    // 滑行計時
    if (p->state == P_STATE_SLIDE) {
        p->slideTimer -= dt;
        if (p->slideTimer <= 0.0f) {
            p->state = P_STATE_RUN;
        }
    }

    // 道具計時(跑鞋/滑板由 main 啟動,這裡只倒數)
    if (p->sneakerTimer > 0) {
        p->sneakerTimer -= dt;
        if (p->sneakerTimer <= 0.0f) { p->sneakers = false; p->sneakerTimer = 0; }
    }
    if (p->hoverboardTimer > 0) {
        p->hoverboardTimer -= dt;
        if (p->hoverboardTimer <= 0.0f) { p->hoverboard = false; p->hoverboardTimer = 0; }
    }

    // 前進
    p->z -= speed * dt;
    p->distance += speed * dt;

    // 分數(距離 + 金幣)
    p->score += speed * dt * p->multiplier;

    // 動畫計時
    p->runAnim += dt * (8.0f + speed * 0.3f);
    p->limbSwing = sinf(p->runAnim) * 0.6f;
}

// 繪製玩家(由多個立方體組成的 simple 人形,含帽子/背包/鞋子)
void PlayerDraw(const Player *p) {
    bool sliding = (p->state == P_STATE_SLIDE);
    float bodyH = sliding ? PLAYER_SLIDE_HEIGHT : PLAYER_HEIGHT;
    float baseY = p->y;

    // 身體主色
    Color bodyColor = COL_PLAYER;
    Color headColor = CLITERAL(Color){ 255, 220, 180, 255 };  // 皮膚
    Color limbColor = CLITERAL(Color){ 60, 90, 160, 255 };    // 褲子藍
    Color packColor = CLITERAL(Color){ 90, 200, 120, 255 };   // 綠背包
    Color shoeColor = p->sneakers
        ? CLITERAL(Color){ 255, 60, 60, 255 }     // 跑鞋:紅
        : CLITERAL(Color){ 240, 240, 240, 255 };  // 白球鞋

    // 換跑道時身體傾斜(用 x 偏移模擬)
    float lean = p->targetX - p->x;
    if (lean > 0.4f) lean = 0.4f;
    if (lean < -0.4f) lean = -0.4f;
    float leanX = lean * 0.6f;

    // === 頭部 ===
    float headY = baseY + bodyH - 0.25f;
    DrawCube((Vector3){ p->x + leanX, headY, p->z }, 0.5f, 0.5f, 0.5f, headColor);

    // === 耶誕老公公帽(白色帽檐 + 紅帽身 + 白色絨球,微向後傾) ===
    Color santaRed  = COL_XMAS_RED;
    Color santaWhite = COL_SNOW;
    // 白色帽檐(繞頭一圈)
    DrawCube((Vector3){ p->x + leanX, headY + 0.24f, p->z },
             0.58f, 0.14f, 0.58f, santaWhite);
    // 帽身(紅色,往上縮小、往後傾)
    DrawCube((Vector3){ p->x + leanX, headY + 0.38f, p->z + 0.04f },
             0.5f, 0.16f, 0.5f, santaRed);
    DrawCube((Vector3){ p->x + leanX, headY + 0.52f, p->z + 0.1f },
             0.38f, 0.14f, 0.38f, santaRed);
    DrawCube((Vector3){ p->x + leanX, headY + 0.64f, p->z + 0.18f },
             0.26f, 0.12f, 0.26f, santaRed);
    // 白色絨球(帽尖)
    DrawCube((Vector3){ p->x + leanX, headY + 0.72f, p->z + 0.28f },
             0.2f, 0.2f, 0.2f, santaWhite);

    // === 軀幹 ===
    float torsoY = baseY + bodyH * 0.55f;
    DrawCube((Vector3){ p->x + leanX * 0.5f, torsoY, p->z },
             PLAYER_WIDTH, bodyH * 0.5f, PLAYER_DEPTH, bodyColor);

    // === 背包(背後 +z) ===
    if (!sliding) {
        DrawCube((Vector3){ p->x + leanX * 0.5f, torsoY + 0.05f, p->z + 0.55f },
                 0.55f, 0.65f, 0.28f, packColor);
    }

    if (!sliding) {
        // === 雙腿(跑步擺動)+ 鞋子 ===
        float legSwing = p->limbSwing;
        float legY = baseY + bodyH * 0.15f;
        // 左腿
        DrawCube((Vector3){ p->x - 0.22f, legY, p->z + legSwing * 0.3f },
                 0.28f, 0.7f, 0.28f, limbColor);
        // 右腿
        DrawCube((Vector3){ p->x + 0.22f, legY, p->z - legSwing * 0.3f },
                 0.28f, 0.7f, 0.28f, limbColor);
        // 左鞋
        DrawCube((Vector3){ p->x - 0.22f, legY - 0.38f, p->z + legSwing * 0.3f - 0.06f },
                 0.3f, 0.14f, 0.42f, shoeColor);
        // 右鞋
        DrawCube((Vector3){ p->x + 0.22f, legY - 0.38f, p->z - legSwing * 0.3f - 0.06f },
                 0.3f, 0.14f, 0.42f, shoeColor);

        // === 雙臂(擺動) ===
        float armY = baseY + bodyH * 0.6f;
        DrawCube((Vector3){ p->x - 0.55f, armY, p->z - legSwing * 0.3f },
                 0.2f, 0.6f, 0.2f, bodyColor);
        DrawCube((Vector3){ p->x + 0.55f, armY, p->z + legSwing * 0.3f },
                 0.2f, 0.6f, 0.2f, bodyColor);
    } else {
        // 滑行時:身體放低、四肢縮後
        DrawCube((Vector3){ p->x, baseY + 0.3f, p->z + 0.4f },
                 0.6f, 0.4f, 1.2f, limbColor);
    }

    // === 滑板(腳下發光板) ===
    if (p->hoverboard) {
        DrawCube((Vector3){ p->x, baseY - 0.08f, p->z },
                 1.1f, 0.12f, 1.7f,
                 CLITERAL(Color){ 60, 220, 255, 255 });
        // 板底光暈
        DrawCube((Vector3){ p->x, baseY - 0.18f, p->z },
                 1.3f, 0.06f, 1.9f,
                 CLITERAL(Color){ 60, 220, 255, 70 });
    }

    // === 噴射背包啟動中:雙引擎 + 火焰 ===
    if (p->jetpack) {
        float fy = torsoY - 0.1f;
        DrawCube((Vector3){ p->x - 0.2f, fy, p->z + 0.6f },
                 0.18f, 0.55f, 0.18f,
                 CLITERAL(Color){ 200, 200, 210, 255 });
        DrawCube((Vector3){ p->x + 0.2f, fy, p->z + 0.6f },
                 0.18f, 0.55f, 0.18f,
                 CLITERAL(Color){ 200, 200, 210, 255 });
        // 火焰(閃爍)
        float fl = 0.35f + sinf(p->runAnim * 8.0f) * 0.18f;
        DrawCube((Vector3){ p->x - 0.2f, fy - 0.4f - fl * 0.5f, p->z + 0.6f },
                 0.14f, fl, 0.14f,
                 CLITERAL(Color){ 255, 160, 40, 255 });
        DrawCube((Vector3){ p->x + 0.2f, fy - 0.4f - fl * 0.5f, p->z + 0.6f },
                 0.14f, fl, 0.14f,
                 CLITERAL(Color){ 255, 200, 60, 255 });
    }

    // 影子(地面圓片)
    DrawCircle3D((Vector3){ p->x, 0.02f, p->z }, 0.6f,
                 (Vector3){ 1, 0, 0 }, 90.0f,
                 CLITERAL(Color){ 0, 0, 0, 60 });
}

// 取得碰撞盒
Rectangle3D PlayerGetBounds(const Player *p) {
    Rectangle3D b;
    bool sliding = (p->state == P_STATE_SLIDE);
    float h = sliding ? PLAYER_SLIDE_HEIGHT : PLAYER_HEIGHT;
    b.x = p->x;
    b.y = p->y + h * 0.5f;
    b.z = p->z;
    b.w = PLAYER_WIDTH;
    b.h = h;
    b.d = PLAYER_DEPTH;
    return b;
}