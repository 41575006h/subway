// items.h - 金幣與道具模組
// 負責：金幣生成/回收/收集、旋轉動畫、道具(倍率/磁鐵)
#ifndef ITEMS_H
#define ITEMS_H

#include "config.h"
#include "obstacles.h"

// 道具類型
typedef enum {
    POWERUP_NONE = 0,
    POWERUP_MULTIPLIER,   // 2x 分數
    POWERUP_MAGNET,       // 磁鐵(自動吸幣)
    POWERUP_JETPACK,      // 噴射背包(飛行 + 無敵)
    POWERUP_SNEAKERS,     // 超級跑鞋(跳更高)
    POWERUP_HOVERBOARD    // 滑板(擋一次撞擊)
} PowerUpType;

// 單個金幣
typedef struct Coin {
    float x, y, z;
    bool active;
    bool collected;
    float rotY;          // 旋轉角度
    bool isPowerUp;      // 是否為道具(而非一般金幣)
    PowerUpType power;   // 道具類型
} Coin;

// 道具管理器
typedef struct Items {
    Coin coins[80];        // 金幣池
    float cursorZ;         // 生成游標
    float nextInterval;

    // 道具效果狀態
    float magnetTimer;     // 磁鐵剩餘時間
    float multiplierTimer; // 倍率剩餘時間
} Items;

// 初始化
void ItemsInit(Items *it);

// 更新(生成、回收、旋轉、效果計時)
// 傳入障礙物資料,讓金幣配合障礙物生成
void ItemsUpdate(Items *it, const Obstacles *obs, float playerZ, float playerX, float dt, float playerSpeed);

// 偵測玩家是否-collection,回傳收集到的金幣數與觸发的道具
// 回傳:收集金幣數(填入 collectedCoins),道具類型(填入 triggeredPower,若無則 NONE)
int ItemsCollect(Items *it, Rectangle3D playerBounds, int *collectedCoins, PowerUpType *triggeredPower);

// 繪製金幣/道具
void ItemsDraw(const Items *it, float playerZ);

// 取得目前道具效果(供 UI 顯示)
bool ItemsHasMagnet(const Items *it);
bool ItemsHasMultiplier(const Items *it);

#endif // ITEMS_H