// world.h - 世界環境模組
// 負責：地面、軌道、兩旁建築、燈光、攝影機、天空
#ifndef WORLD_H
#define WORLD_H

#include "config.h"

// 世界資料(管理環境物件)
typedef struct World {
    Camera3D camera;        // 3D 攝影機
    float scrollZ;          // 世界滾動偏移(用於地面/建築循環)
    float camY;             // 攝影機平滑高度(跟隨斜坡/車頂)
} World;

// 初始化世界(建立攝影機、預生成建築)
void WorldInit(World *w);

// 更新世界(讓建築隨玩家滾動、更新攝影機)
// playerZ: 玩家目前 z 座標
// playerX: 玩家目前 x 座標(攝影機微跟)
void WorldUpdate(World *w, float playerZ, float playerX, float supportY, float playerY, float dt);

// 繪製世界環境(地面、軌道、建築、鐵軌)
void WorldDraw(const World *w, float playerZ);

// 設定 Lighting(方向光)
void WorldSetupLighting(void);

// === 天空/飄雪(2D 螢幕空間) ===
// 冬夜天空漸層 + 月亮 + 星星(BeginMode3D 前呼叫)
void WorldDrawSky(void);
// 飄雪粒子更新(每幀呼叫,傳 dt)
void WorldUpdateSnow(float dt);
// 飄雪繪製(EndMode3D 後、HUD 前呼叫)
void WorldDrawSnow(void);
// 螢幕疊加特效:高速速度線 + 暗角(speedRatio 0~1 為速度比例)
void WorldDrawOverlay(float speedRatio);

// === 隧道查詢(供障礙物/金幣/碰撞模組使用) ===
// z 是否位於隧道區段內
bool WorldInTunnel(float z);
// 若 z 在隧道內,回傳該隧道遠端 zFront(讓生成游標跳過隧道);否則回傳 z 本身
float WorldTunnelExit(float z);
// z 處某跑道是否被隧道分隔牆擋住(僅類型1中央分隔擋中跑道)
bool WorldLaneBlockedByTunnel(float z, int lane);
// 回傳 z 附近的隧道碰撞盒(類型1中央分隔牆),回傳數量
int WorldGetTunnelColliders(float z, Rectangle3D *out, int maxCount);

// 繪製保安 + 警犬追逐(chaseTimer > 0 時顯示,跟在玩家後方奔跑,跟隨玩家換跑道)
void WorldDrawChase(float playerZ, float playerX, float chaseTimer);

#endif // WORLD_H