// player.h - 玩家角色模組
// 負責：玩家狀態、移動控制(換跑道/跳躍/滑行)、3D 模型繪製與動畫
#ifndef PLAYER_H
#define PLAYER_H

#include "config.h"

// 玩家動作狀態
typedef enum {
    P_STATE_RUN = 0,
    P_STATE_JUMP,
    P_STATE_SLIDE,
    P_STATE_FALL,
    P_STATE_FLY              // 噴射背包飛行中
} PlayerState;

// 玩家資料結構
typedef struct Player {
    // 位置
    float x, y, z;          // 世界座標 (y=0 為地面)
    int lane;               // 目前跑道 0/1/2
    float targetX;          // 目標 x(換跑道平滑移動用)

    // 物理
    float velY;             // 垂直速度
    bool grounded;          // 是否著地

    // 狀態
    PlayerState state;
    float slideTimer;       // 剩餘滑行時間

    // 噴射背包
    bool jetpack;           // 是否啟動中
    float jetpackTimer;     // 剩餘時間(秒)

    // 超級跑鞋(跳更高)
    bool sneakers;
    float sneakerTimer;

    // 滑板(擋一次撞擊 + 持續時間)
    bool hoverboard;
    float hoverboardTimer;

    // 動畫
    float runAnim;          // 跑步動畫計時器
    float limbSwing;        // 四肢擺動角度

    // 遊戲資料
    int coins;              // 收集的金幣數
    float distance;         // 跑距離
    float speed;            // 目前前進速度
    float score;            // 分數
    float multiplier;       // 分數倍率
} Player;

// 初始化玩家(重設所有狀態)
void PlayerInit(Player *p);

// 處理輸入(鍵盤 + 觸控滑動手勢:換跑道、跳躍、滑行)
// 回傳是否發出了動作(用於播放音效)
bool PlayerHandleInput(Player *p);

// 更新玩家物理與狀態
// speed: 目前世界前進速度
// supportY: 玩家腳下可站立的高度(地面=0、斜坡/車頂=該高度),由 collision 模組計算
void PlayerUpdate(Player *p, float dt, float speed, float supportY);

// 繪製玩家 3D 模型(含跑步/跳躍/滑行動畫)
void PlayerDraw(const Player *p);

// 取得玩家目前的碰撞盒(用於碰撞偵測)
Rectangle3D PlayerGetBounds(const Player *p);

#endif // PLAYER_H