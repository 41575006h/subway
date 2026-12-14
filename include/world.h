// world.h - 世界環境模組
// 負責：地面、軌道、兩旁建築、燈光、攝影機、天空
#ifndef WORLD_H
#define WORLD_H

#include "config.h"

// 世界資料(管理環境物件)
typedef struct World {
    Camera3D camera;        // 3D 攝影機
    float scrollZ;          // 世界滾動偏移(用於地面/建築循環)
} World;

// 初始化世界(建立攝影機、預生成建築)
void WorldInit(World *w);

// 更新世界(讓建築隨玩家滾動、更新攝影機)
// playerZ: 玩家目前 z 座標
// playerX: 玩家目前 x 座標(攝影機微跟)
void WorldUpdate(World *w, float playerZ, float playerX, float dt);

// 繪製世界環境(地面、軌道、建築、鐵軌)
void WorldDraw(const World *w, float playerZ);

// 設定 Lighting(方向光)
void WorldSetupLighting(void);

// 繪製保安 + 警犬追逐(chaseTimer > 0 時顯示,跟在玩家後方奔跑)
void WorldDrawChase(float playerZ, float chaseTimer);

#endif // WORLD_H