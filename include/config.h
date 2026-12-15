// config.h - 共用設定與常數
// 所有模組共用的遊戲參數、尺寸、顏色定義
#ifndef CONFIG_H
#define CONFIG_H

#include "raylib.h"
#include <stdbool.h>
#include <math.h>

// ===== 視窗 =====
#define SCREEN_WIDTH   1600
#define SCREEN_HEIGHT  900
#define TARGET_FPS     60

// ===== 跑道 =====
#define LANE_WIDTH     2.6f          // 每條跑道的寬度
#define LANE_COUNT     3             // 跑道數量
#define LANE_X_0       (-LANE_WIDTH) // 左跑道 x
#define LANE_X_1       0.0f          // 中跑道 x
#define LANE_X_2       LANE_WIDTH    // 右跑道 x

// ===== 玩家物理 =====
#define GRAVITY        38.0f         // 重力加速度
#define JUMP_SPEED     16.5f         // 跳躍初速度(頂點約 3.58;車頂 4.2 高于此值,一般跳躍無法上火車)
#define SLIDE_TIME     0.6f          // 滑行持續時間(秒)
#define LANE_SWITCH_SPEED 12.0f      // 換跑道平滑速度

// ===== 斜坡與車頂 =====
#define RAMP_HEIGHT    4.2f          // 斜坡高度(=火車車頂高度;需 > 跳躍頂點 3.58,跳躍無法上火車)
#define RAMP_DEPTH     6.0f          // 斜坡長度(z 方向;加高後拉長避免太陡)
#define ROOF_TOLERANCE 0.45f         // 站在車頂上的判定容差

// ===== 噴射背包 =====
#define JETPACK_HEIGHT   6.5f        // 飛行高度
#define JETPACK_CLIMB    9.0f        // 爬升速度
#define JETPACK_DURATION 6.0f        // 持續時間(秒)

// ===== 道具效果 =====
#define SNEAKER_DURATION   8.0f         // 超級跑鞋持續時間
#define SNEAKER_JUMP_MULT  1.35f        // 跑鞋跳躍高度倍率
#define HOVERBOARD_DURATION 10.0f       // 滑板持續時間(可擋一次撞擊)
#define FAST_FALL_SPEED    32.0f        // 快速下墜速度(跳躍中按下滑行)

// ===== 保安追逐 =====
#define GUARD_START_CHASE 4.0f       // 開局追逐時間(秒)
#define GUARD_GRAZE_CHASE 6.0f       // 擦撞後追逐時間(秒)
#define GRAZE_COOLDOWN    1.2f       // 擦撞後無敵時間(秒)

// ===== 速度 =====
#define BASE_SPEED     11.0f         // 初始前進速度
#define MAX_SPEED      34.0f         // 最大速度
#define SPEED_RAMP     0.12f         // 每秒速度增量

// ===== 世界生成 =====
#define SPAWN_AHEAD    90.0f         // 在玩家前方多遠生成物件
#define RECYCLE_BEHIND 20.0f         // 落到玩家後方多遠就回收
#define SEGMENT_LENGTH 30.0f         // 每個軌道區段長度

// ===== 玩家尺寸 =====
#define PLAYER_WIDTH   0.9f
#define PLAYER_HEIGHT  1.8f
#define PLAYER_DEPTH   0.9f
#define PLAYER_SLIDE_HEIGHT 0.9f     // 滑行時的高度

// ===== 遊戲狀態 =====
typedef enum {
    STATE_MENU = 0,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_GAMEOVER
} GameState;

// ===== 共用顏色(聖誕主題) =====
#define COL_SKY        CLITERAL(Color){ 18, 28, 62, 255 }     // 耶誕夜天空(深藍)
#define COL_GROUND     CLITERAL(Color){ 228, 236, 248, 255 }  // 雪地(白雪)
#define COL_TRACK      CLITERAL(Color){ 96, 84, 74, 255 }     // 軌道(深棕)
#define COL_RAIL       CLITERAL(Color){ 205, 210, 220, 255 }  // 鐵軌(亮鋼)
#define COL_PLAYER     CLITERAL(Color){ 255, 140, 60, 255 }   // 玩家橘
#define COL_COIN       CLITERAL(Color){ 255, 215, 0, 255 }    // 金幣金
#define COL_OBSTACLE   CLITERAL(Color){ 200, 60, 60, 255 }    // 障礙紅
#define COL_TRAIN      CLITERAL(Color){ 178, 42, 48, 255 }    // 火車(耶誕紅)
#define COL_UI_BG      CLITERAL(Color){ 16, 24, 52, 230 }     // UI 背景(深夜藍)
#define COL_UI_TEXT    CLITERAL(Color){ 255, 255, 255, 255 }  // UI 文字
#define COL_UI_ACCENT  CLITERAL(Color){ 255, 200, 60, 255 }   // UI 強調色

// 耶誕專用色
#define COL_SNOW       CLITERAL(Color){ 245, 248, 255, 255 }  // 純白雪
#define COL_XMAS_RED   CLITERAL(Color){ 200, 45, 50, 255 }    // 耶誕紅
#define COL_XMAS_GREEN CLITERAL(Color){ 38, 125, 66, 255 }    // 耶誕綠
#define COL_XMAS_GOLD  CLITERAL(Color){ 255, 205, 70, 255 }   // 耶誕金

// 取得某跑道的 x 座標
static inline float LaneX(int lane) {
    switch (lane) {
        case 0:  return LANE_X_0;
        case 1:  return LANE_X_1;
        default: return LANE_X_2;
    }
}

// ===== 三維長方體(碰撞盒,多模組共用) =====
typedef struct Rectangle3D {
    float x, y, z;      // 中心座標
    float w, h, d;      // 尺寸(全長)
} Rectangle3D;

// AABB 碰撞偵測:兩個 3D 長方體是否重疊
static inline bool CheckCollision3D(Rectangle3D a, Rectangle3D b) {
    return fabsf(a.x - b.x) < (a.w + b.w) * 0.5f &&
           fabsf(a.y - b.y) < (a.h + b.h) * 0.5f &&
           fabsf(a.z - b.z) < (a.d + b.d) * 0.5f;
}

#endif // CONFIG_H