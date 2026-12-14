// collision.h - 碰撞偵測模組
// 負責：玩家 vs 障礙物/金幣的碰撞判定、碰撞結果處理
#ifndef COLLISION_H
#define COLLISION_H

#include "config.h"
#include "player.h"
#include "obstacles.h"
#include "items.h"

// 碰撞結果
typedef enum {
    COLLIDE_NONE = 0,    // 無碰撞
    COLLIDE_OBSTACLE,    // 撞到障礙 -> 遊戲結束
    COLLIDE_COIN         // 吃到金幣/道具
} CollisionResult;

// 檢查玩家與所有障礙物的碰撞
// supportY: 玩家腳下支撐高度(>0 表示站在斜坡/車頂上,
//           此時跳過同跑道火車碰撞,避免爬坡頂端時碰撞盒前緣誤判)
// 回傳:是否撞到障礙物
bool CollisionCheckObstacles(const Player *p, const Obstacles *o, float supportY);

// 檢查玩家是否「擦撞」移動中的火車(差一點撞上,但未碰撞)
// 用於觸發保安追逐
bool CollisionCheckGraze(const Player *p, const Obstacles *o);

// 計算玩家腳下的支撐高度(地面=0、斜坡/車頂=該高度)
// 供 PlayerUpdate 使用
float CollisionGetSupportY(const Player *p, const Obstacles *o);

// 檢查玩家與金幣/道具的碰撞(並處理收集)
// 回傳:收集到的金幣數,觸發的道具
CollisionResult CollisionCheckItems(Player *p, Items *it, int *coinsGained, PowerUpType *power);

#endif // COLLISION_H