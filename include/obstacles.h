// obstacles.h - 障礙物模組
// 負責：障礙物生成、回收、三種類型(路障/橫桿/火車)、繪製
#ifndef OBSTACLES_H
#define OBSTACLES_H

#include "config.h"

// 障礙物類型
typedef enum {
    OBS_BARRIER = 0,   // 低矮路障(紅白柵欄):需要跳躍越過 Y:0~1.0
    OBS_OVERHEAD,      // 高架路障(門框型):需要翻滾/滑行 Y:1.1~2.5
    OBS_TRAIN,         // 火車:需要換跑道閃避(車身長)
    OBS_RAMP,          // 斜坡:可走上車頂(無致命碰撞)
    OBS_COMPOSITE      // 雙層複合路障:0~2.5 無空隙,強迫換道
} ObstacleType;

// 單個障礙物
typedef struct Obstacle {
    ObstacleType type;
    float x, y, z;       // 中心座標
    float w, h, d;       // 尺寸
    int lane;            // 所在跑道
    bool active;         // 是否使用中
    bool moving;         // 火車是否移動(往玩家方向)
    float moveSpeed;     // 移動速度
} Obstacle;

// 障礙物管理器
typedef struct Obstacles {
    Obstacle pool[48];   // 物件池
    float cursorZ;       // 生成游標(往前推進)
    float nextInterval;  // 下個間距
} Obstacles;

// 初始化障礙物系統
void ObstaclesInit(Obstacles *o);

// 更新(生成新障礙、回收、移動火車)
// playerZ: 玩家 z 座標
void ObstaclesUpdate(Obstacles *o, float playerZ, float dt, float playerSpeed);

// 繪製所有啟用中的障礙物
void ObstaclesDraw(const Obstacles *o, float playerZ);

// 取得所有啟用障礙物的碰撞盒(回傳數量,填入 array)
// types: 可為 NULL;若非 NULL 則同時輸出每個碰撞盒的障礙物類型
// 回傳:實際障礙物數量(最多 maxCount)
int ObstaclesGetColliders(const Obstacles *o, Rectangle3D *array, int maxCount,
                          float playerZ, ObstacleType *types);

// 取得「移動中火車」的碰撞盒(用於擦撞偵測)
int ObstaclesGetMovingColliders(const Obstacles *o, Rectangle3D *array, int maxCount, float playerZ);

// 計算玩家腳下的支撐高度(地面=0、斜坡=插值高度、車頂=RAMP_HEIGHT)
// x/z: 玩家位置; playerY: 玩家目前腳下高度(車頂判定用)
// 回傳:支撐高度; 同時輸出是否站在斜坡/車頂上(onRampOrRoof)
float ObstaclesGetSupportY(const Obstacles *o, float x, float z, float playerY, bool *onRampOrRoof);

// --- 金幣配合障礙物:查詢指定 z 附近的障礙物資訊 ---
// 障礙物摘要(供金幣生成參考)
typedef struct ObstacleInfo {
    ObstacleType type;
    float x, z;       // 中心位置
    float w, d;       // 尺寸
    int lane;
    bool moving;
} ObstacleInfo;

// 查詢 z 附近 rangeZ 範圍內的障礙物(最多 maxOut 個)
// 回傳:實際找到數量
int ObstaclesQueryNearby(const Obstacles *o, float z, float rangeZ,
                         ObstacleInfo *out, int maxOut);

// 查詢指定 z 附近、指定跑道是否有阻擋(回傳 true = 該跑道被擋)
bool ObstaclesLaneBlocked(const Obstacles *o, float z, float rangeZ, int lane);

#endif // OBSTACLES_H