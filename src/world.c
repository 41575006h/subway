// world.c - 世界環境實作(地鐵風格)
// 元素:地面、軌道、枕木、側牆(塗鴉)、柱、橫梁+吊燈、隧道拱門、兩旁建築
#include "world.h"
#include <stdlib.h>
#include <math.h>

// === 環境物件池 ===
#define MAX_BUILDINGS 56      // 28 近景 + 28 遠景天際線
#define NEAR_BUILDINGS 28
#define MAX_TIES      80
#define TIE_SPACING   2.5f
#define BUILDING_SPACING 14.0f
#define FAR_BUILDING_SPACING 20.0f

// === 樹木池(軌道兩側,雪松) ===
#define MAX_TREES 40
#define TREE_SPACING 7.0f

// === 地鐵道具池(側牆/柱/橫梁/拱門) ===
#define MAX_PROPS 200
#define PROP_SPACING 4.0f

typedef enum {
    PROP_WALL = 0,    // 側牆區段(兩側各一片)
    PROP_PILLAR,      // 支撐柱(單側)
    PROP_GANTRY,      // 橫梁 + 吊燈
    PROP_ARCH         // 隧道拱門
} PropType;

// === 隧道區段池 ===
// type 0 = 中間通道型:封閉隧道(側牆+天花板),三條跑道都可穿越
// type 1 = 中央分隔型:中間跑道實心牆、兩邊開放(強迫換道)
#define MAX_TUNNELS    6
#define TUNNEL_MIN_LEN 24.0f
#define TUNNEL_MAX_LEN 48.0f
#define TUNNEL_GAP     60.0f  // 兩隧道間最短空隙

typedef struct Tunnel {
    float zFront;   // 遠端(更負)
    float zBack;    // 近端(靠近玩家)
    int   type;     // 0=中間通道 / 1=中央分隔
} Tunnel;

// === 路燈池(軌道分隔線上,兩側交替,純裝飾不碰撞) ===
#define MAX_LAMPS    40
#define LAMP_SPACING 16.0f

typedef struct Lamp {
    float z;
    int   side;   // -1=左分隔線(x=-1.3) / +1=右分隔線(x=+1.3)
} Lamp;

typedef struct Prop {
    float z;
    int type;         // PropType
    int side;         // -1 左 / +1 右
    Color color;      // 塗鴉色/柱 band 色
} Prop;

typedef struct Tie { float z; } Tie;

typedef struct Building {
    float x, z;       // 位置
    float w, h, d;    // 尺寸
    Color color;
    int layer;        // 0=近景 / 1=遠景天際線
    int style;        // 0=平頂 1=分段退台 2=圓頂 3=天線
    int seed;         // 窗戶亮滅/閃燈相位用的隨機種子
} Building;

typedef struct Tree {
    float z;
    int side;         // -1 左 / +1 右
    float scale;      // 樹木大小 0.8~1.4
} Tree;

static Building g_buildings[MAX_BUILDINGS];
static Tie      g_ties[MAX_TIES];
static Prop     g_props[MAX_PROPS];
static Tunnel   g_tunnels[MAX_TUNNELS];
static Lamp     g_lamps[MAX_LAMPS];
static Tree     g_trees[MAX_TREES];
static int      g_propCounter = 0;
static bool     g_inited = false;

// 塗鴉/側牆調色盤(鮮豔卡通風)
static Color RandomWallColor(void) {
    Color palette[] = {
        CLITERAL(Color){ 255, 105, 120, 255 },  // 桃紅
        CLITERAL(Color){ 255, 170, 60, 255 },   // 橘
        CLITERAL(Color){ 255, 215, 80, 255 },   // 黃
        CLITERAL(Color){ 90, 200, 130, 255 },   // 綠
        CLITERAL(Color){ 80, 180, 240, 255 },   // 藍
        CLITERAL(Color){ 180, 120, 240, 255 },  // 紫
        CLITERAL(Color){ 255, 140, 190, 255 },  // 粉
    };
    int n = (int)(sizeof(palette) / sizeof(palette[0]));
    return palette[GetRandomValue(0, n - 1)];
}

// 近景建築調色盤(冬季城市:磚紅/石板藍/奶油/松綠)
static Color RandomBuildingColor(void) {
    Color palette[] = {
        CLITERAL(Color){ 178, 96, 84, 255 },    // 磚紅
        CLITERAL(Color){ 108, 130, 168, 255 },  // 石板藍
        CLITERAL(Color){ 226, 200, 160, 255 },  // 奶油
        CLITERAL(Color){ 96, 140, 110, 255 },   // 松綠
        CLITERAL(Color){ 150, 120, 150, 255 },  // 紫灰
        CLITERAL(Color){ 200, 150, 110, 255 },  // 暖砂
        CLITERAL(Color){ 130, 150, 175, 255 },  // 霧藍
    };
    int n = (int)(sizeof(palette) / sizeof(palette[0]));
    return palette[GetRandomValue(0, n - 1)];
}

// 遠景天際線調色盤(藍灰剪影,比天空亮一點才有層次)
static Color RandomFarColor(void) {
    Color palette[] = {
        CLITERAL(Color){ 74, 88, 128, 255 },
        CLITERAL(Color){ 62, 74, 110, 255 },
        CLITERAL(Color){ 88, 100, 138, 255 },
        CLITERAL(Color){ 54, 64, 98, 255 },
    };
    int n = (int)(sizeof(palette) / sizeof(palette[0]));
    return palette[GetRandomValue(0, n - 1)];
}

// layer 0=近景(多樣造型) / 1=遠景(高瘦剪影)
static void InitBuilding(Building *b, float z, int side, int layer) {
    b->z = z;
    b->layer = layer;
    b->seed = GetRandomValue(0, 999);
    if (layer == 1) {
        float dist = 20.0f + (float)GetRandomValue(0, 12);
        b->x = side * dist;
        b->w = 5.0f + (float)GetRandomValue(0, 5);
        b->h = 12.0f + (float)GetRandomValue(0, 16);
        b->d = 6.0f + (float)GetRandomValue(0, 5);
        b->color = RandomFarColor();
        b->style = 0;
    } else {
        float dist = 10.5f + (float)GetRandomValue(0, 5);
        b->x = side * dist;
        b->w = 4.0f + (float)GetRandomValue(0, 3);
        b->h = 6.0f + (float)GetRandomValue(0, 10);
        b->d = 6.0f + (float)GetRandomValue(0, 4);
        b->color = RandomBuildingColor();
        b->style = GetRandomValue(0, 99) % 5;  // 0~4:圓頂/退台/天線各約 20%
    }
}

// 依計數決定道具類型(每 10 個區段一個循環)
static void AssignProp(Prop *p, float z) {
    int slot = g_propCounter % 10;
    g_propCounter++;
    p->z = z;
    p->color = RandomWallColor();
    p->side = (GetRandomValue(0, 1) == 0) ? -1 : 1;

    if (slot == 0) {
        p->type = PROP_ARCH;
    } else if (slot == 5) {
        p->type = PROP_GANTRY;
    } else if (slot == 3 || slot == 7) {
        p->type = PROP_PILLAR;
    } else {
        p->type = PROP_WALL;
    }
}

void WorldInit(World *w) {
    w->camera = (Camera3D){
        .position = (Vector3){ 0, 5.5f, 9.0f },
        .target   = (Vector3){ 0, 1.5f, -6.0f },
        .up       = (Vector3){ 0, 1, 0 },
        .fovy     = 60.0f,
        .projection = CAMERA_PERSPECTIVE
    };
    w->scrollZ = 0.0f;
    w->camY = 5.5f;

    for (int i = 0; i < MAX_TIES; i++) {
        g_ties[i].z = -(float)i * TIE_SPACING;
    }

    // 建築池:近景(每側 14 棟,間距 14m) + 遠景天際線(每側 14 棟,間距 20m)
    for (int i = 0; i < NEAR_BUILDINGS; i++) {
        int side = (i % 2 == 0) ? -1 : 1;
        float z = -(float)(i / 2) * BUILDING_SPACING;
        InitBuilding(&g_buildings[i], z, side, 0);
    }
    for (int i = NEAR_BUILDINGS; i < MAX_BUILDINGS; i++) {
        int k = i - NEAR_BUILDINGS;
        int side = (k % 2 == 0) ? -1 : 1;
        float z = -(float)(k / 2) * FAR_BUILDING_SPACING;
        InitBuilding(&g_buildings[i], z, side, 1);
    }

    // 樹木池:每 7m 一棵,兩側交替
    for (int i = 0; i < MAX_TREES; i++) {
        g_trees[i].z = -(float)i * TREE_SPACING;
        g_trees[i].side = (i % 2 == 0) ? -1 : 1;
        g_trees[i].scale = 0.8f + (float)GetRandomValue(0, 6) / 10.0f;
    }

    // 道具池:往前鋪
    g_propCounter = 0;
    for (int i = 0; i < MAX_PROPS; i++) {
        float z = -(float)i * PROP_SPACING;
        AssignProp(&g_props[i], z);
    }

    // 隧道池:往前鋪(第一條在 -80m,長度/空隙隨機,類型隨機)
    float tz = -80.0f;
    for (int i = 0; i < MAX_TUNNELS; i++) {
        float len = TUNNEL_MIN_LEN + (float)GetRandomValue(0, (int)(TUNNEL_MAX_LEN - TUNNEL_MIN_LEN));
        g_tunnels[i].zBack = tz;
        g_tunnels[i].zFront = tz - len;
        g_tunnels[i].type = (GetRandomValue(0, 99) < 40) ? 1 : 0;  // 40% 中央分隔型
        tz = g_tunnels[i].zFront - (TUNNEL_GAP + (float)GetRandomValue(0, 40));
    }

    // 路燈池:每 8m 一座,兩側交替
    for (int i = 0; i < MAX_LAMPS; i++) {
        g_lamps[i].z = -(float)i * LAMP_SPACING;
        g_lamps[i].side = (i % 2 == 0) ? -1 : 1;
    }

    g_inited = true;
}

// 找最前面的 z(最負)
static float MinZProp(void) {
    float m = g_props[0].z;
    for (int i = 1; i < MAX_PROPS; i++)
        if (g_props[i].z < m) m = g_props[i].z;
    return m;
}
static float MinZBuildingLayer(int layer) {
    float m = 0.0f;
    bool first = true;
    for (int i = 0; i < MAX_BUILDINGS; i++) {
        if (g_buildings[i].layer != layer) continue;
        if (first || g_buildings[i].z < m) { m = g_buildings[i].z; first = false; }
    }
    return m;
}
static float MinZTunnel(void) {
    float m = g_tunnels[0].zFront;
    for (int i = 1; i < MAX_TUNNELS; i++)
        if (g_tunnels[i].zFront < m) m = g_tunnels[i].zFront;
    return m;
}
static float MinZLamp(void) {
    float m = g_lamps[0].z;
    for (int i = 1; i < MAX_LAMPS; i++)
        if (g_lamps[i].z < m) m = g_lamps[i].z;
    return m;
}

void WorldUpdate(World *w, float playerZ, float playerX, float supportY, float playerY, float dt) {
    (void)dt;

    // 枕木回收
    for (int i = 0; i < MAX_TIES; i++) {
        if (g_ties[i].z > playerZ + RECYCLE_BEHIND) {
            float minZ = g_ties[0].z;
            for (int j = 1; j < MAX_TIES; j++)
                if (g_ties[j].z < minZ) minZ = g_ties[j].z;
            g_ties[i].z = minZ - TIE_SPACING;
        }
    }

    // 建築回收(近景/遠景各自獨立循環,維持左右交替)
    for (int i = 0; i < MAX_BUILDINGS; i++) {
        if (g_buildings[i].z > playerZ + RECYCLE_BEHIND) {
            int layer = g_buildings[i].layer;
            int side = (i % 2 == 0) ? -1 : 1;
            float spacing = (layer == 1) ? FAR_BUILDING_SPACING : BUILDING_SPACING;
            InitBuilding(&g_buildings[i],
                         MinZBuildingLayer(layer) - spacing, side, layer);
        }
    }

    // 樹木回收(移到最前面,依位置決定左右維持交替)
    for (int i = 0; i < MAX_TREES; i++) {
        if (g_trees[i].z > playerZ + RECYCLE_BEHIND) {
            float mz = g_trees[0].z;
            for (int j = 1; j < MAX_TREES; j++)
                if (g_trees[j].z < mz) mz = g_trees[j].z;
            g_trees[i].z = mz - TREE_SPACING;
            int k = (int)(roundf(-g_trees[i].z / TREE_SPACING));
            g_trees[i].side = (k % 2 == 0) ? -1 : 1;
            g_trees[i].scale = 0.8f + (float)GetRandomValue(0, 6) / 10.0f;
        }
    }

    // 道具回收
    for (int i = 0; i < MAX_PROPS; i++) {
        if (g_props[i].z > playerZ + RECYCLE_BEHIND) {
            AssignProp(&g_props[i], MinZProp() - PROP_SPACING);
        }
    }

    // 隧道回收(移到最前面,類型隨機)
    for (int i = 0; i < MAX_TUNNELS; i++) {
        if (g_tunnels[i].zBack > playerZ + RECYCLE_BEHIND) {
            float len = TUNNEL_MIN_LEN + (float)GetRandomValue(0, (int)(TUNNEL_MAX_LEN - TUNNEL_MIN_LEN));
            float gap = TUNNEL_GAP + (float)GetRandomValue(0, 40);
            float zBack = MinZTunnel() - gap;
            g_tunnels[i].zBack = zBack;
            g_tunnels[i].zFront = zBack - len;
            g_tunnels[i].type = (GetRandomValue(0, 99) < 40) ? 1 : 0;
        }
    }

    // 路燈回收(移到最前面,依位置決定左右維持交替)
    for (int i = 0; i < MAX_LAMPS; i++) {
        if (g_lamps[i].z > playerZ + RECYCLE_BEHIND) {
            g_lamps[i].z = MinZLamp() - LAMP_SPACING;
            int k = (int)(roundf(-g_lamps[i].z / LAMP_SPACING));
            g_lamps[i].side = (k % 2 == 0) ? -1 : 1;
        }
    }

    // 攝影機跟隨
    // 攝影機高度平滑跟隨支撐面(斜坡/車頂);一般跳躍不跟,噴射飛行部分跟
    float followY = supportY;
    if (playerY - 3.0f > followY) followY = playerY - 3.0f;
    w->camY += ((5.5f + followY) - w->camY) * fminf(1.0f, dt * 5.0f);
    w->camera.position = (Vector3){ playerX * 0.4f, w->camY, playerZ + 9.0f };
    w->camera.target   = (Vector3){ playerX * 0.2f, w->camY - 4.0f, playerZ - 6.0f };
}

// === 隧道查詢 API ===
bool WorldInTunnel(float z) {
    for (int i = 0; i < MAX_TUNNELS; i++) {
        if (z >= g_tunnels[i].zFront && z <= g_tunnels[i].zBack)
            return true;
    }
    return false;
}

float WorldTunnelExit(float z) {
    for (int i = 0; i < MAX_TUNNELS; i++) {
        if (z >= g_tunnels[i].zFront && z <= g_tunnels[i].zBack)
            return g_tunnels[i].zFront;  // 在隧道內 -> 跳到遠端
    }
    return z;
}

bool WorldLaneBlockedByTunnel(float z, int lane) {
    if (lane != 1) return false;  // 只有中跑道會被分隔牆擋
    for (int i = 0; i < MAX_TUNNELS; i++) {
        if (g_tunnels[i].type == 1 &&
            z >= g_tunnels[i].zFront && z <= g_tunnels[i].zBack)
            return true;
    }
    return false;
}

int WorldGetTunnelColliders(float z, Rectangle3D *out, int maxCount) {
    int n = 0;
    for (int i = 0; i < MAX_TUNNELS && n < maxCount; i++) {
        if (g_tunnels[i].type != 1) continue;  // 只有中央分隔型有碰撞
        // 只回傳玩家附近的隧道
        if (z < g_tunnels[i].zFront - 10.0f || z > g_tunnels[i].zBack + 10.0f)
            continue;
        float zc = (g_tunnels[i].zFront + g_tunnels[i].zBack) * 0.5f;
        float len = g_tunnels[i].zBack - g_tunnels[i].zFront;
        out[n].x = 0.0f;
        out[n].y = 2.25f;
        out[n].z = zc;
        out[n].w = 1.0f;   // 分隔牆厚
        out[n].h = 4.5f;   // 分隔牆高(跳不過去)
        out[n].d = len;
        n++;
    }
    return n;
}

// 繪製單個道具
static void DrawProp(const Prop *p, float playerZ) {
    if (p->z > playerZ + RECYCLE_BEHIND || p->z < playerZ - SPAWN_AHEAD - 10.0f)
        return;

    // 隧道內不畫一般道具(避免與隧道結構重疊)
    if (WorldInTunnel(p->z))
        return;

    switch (p->type) {
        case PROP_WALL: {
            // 兩側牆(塗鴉色)
            for (int s = -1; s <= 1; s += 2) {
                DrawCube((Vector3){ s * 7.0f, 1.3f, p->z },
                         0.6f, 2.6f, PROP_SPACING + 0.2f, p->color);
                // 牆頂深緣
                DrawCube((Vector3){ s * 7.0f, 2.7f, p->z },
                         0.75f, 0.2f, PROP_SPACING + 0.2f,
                         CLITERAL(Color){ 60, 62, 75, 255 });
            }
            break;
        }
        case PROP_PILLAR: {
            // 混凝土柱 + color band
            DrawCube((Vector3){ p->side * 5.6f, 3.0f, p->z },
                     0.9f, 6.0f, 0.9f,
                     CLITERAL(Color){ 130, 130, 135, 255 });
            DrawCube((Vector3){ p->side * 5.6f, 2.0f, p->z },
                     1.0f, 0.8f, 1.0f, p->color);
            break;
        }
        case PROP_GANTRY: {
            // 橫跨鋼梁
            DrawCube((Vector3){ 0, 6.8f, p->z },
                     15.0f, 0.5f, 0.5f,
                     CLITERAL(Color){ 90, 95, 105, 255 });
            // 吊燈(發光黃)
            Color lamp = CLITERAL(Color){ 255, 240, 160, 255 };
            DrawCube((Vector3){ -3.0f, 6.2f, p->z }, 0.8f, 0.3f, 0.8f, lamp);
            DrawCube((Vector3){  3.0f, 6.2f, p->z }, 0.8f, 0.3f, 0.8f, lamp);
            // 燈光暈(半透明)
            Color glow = CLITERAL(Color){ 255, 240, 160, 50 };
            DrawCube((Vector3){ -3.0f, 5.9f, p->z }, 1.6f, 0.1f, 1.6f, glow);
            DrawCube((Vector3){  3.0f, 5.9f, p->z }, 1.6f, 0.1f, 1.6f, glow);
            break;
        }
        case PROP_ARCH: {
            // 低拱門:兩側紅磚短柱(降低高度,不擋天空視角)
            Color arch = CLITERAL(Color){ 190, 90, 80, 255 };
            DrawCube((Vector3){ -6.2f, 2.2f, p->z }, 1.2f, 4.4f, 1.2f, arch);
            DrawCube((Vector3){  6.2f, 2.2f, p->z }, 1.2f, 4.4f, 1.2f, arch);
            // 柱頂燈(點綴)
            DrawCube((Vector3){ -6.2f, 4.5f, p->z }, 0.5f, 0.3f, 0.5f,
                     CLITERAL(Color){ 255, 235, 160, 255 });
            DrawCube((Vector3){  6.2f, 4.5f, p->z }, 0.5f, 0.3f, 0.5f,
                     CLITERAL(Color){ 255, 235, 160, 255 });
            break;
        }
    }
}

// === 隧道繪製 ===
// type 0 = 中間通道型:封閉隧道(側牆+天花板),三跑道都可穿越
// type 1 = 中央分隔型:中間實心分隔牆、兩側開放(強迫選邊跑道)
static void DrawTunnel(const Tunnel *t, float playerZ) {
    // 視距剔除
    if (t->zBack < playerZ - SPAWN_AHEAD - 20.0f || t->zFront > playerZ + RECYCLE_BEHIND)
        return;

    float zc  = (t->zFront + t->zBack) * 0.5f;   // 中心 z
    float len = t->zBack - t->zFront;             // 長度

    Color concrete = CLITERAL(Color){ 78, 80, 90, 255 };    // 混凝土
    Color dark     = CLITERAL(Color){ 55, 57, 66, 255 };    // 深緣
    Color brick    = CLITERAL(Color){ 190, 75, 65, 255 };   // 進出口紅brick
    Color hazard   = CLITERAL(Color){ 250, 200, 60, 255 };  // 警示黃
    Color glow     = CLITERAL(Color){ 255, 240, 180, 255 }; // 燈帶
    Color rib      = CLITERAL(Color){ 66, 68, 78, 255 };    // 結構肋

    if (t->type == 0) {
        // --- 類型0:封閉隧道 ---
        // 側牆(兩側,軌道外緣之外)
        for (int s = -1; s <= 1; s += 2) {
            DrawCube((Vector3){ s * 4.6f, 2.75f, zc }, 0.6f, 5.5f, len, concrete);
            // 牆頂深緣
            DrawCube((Vector3){ s * 4.6f, 5.6f, zc }, 0.8f, 0.25f, len, dark);
            // 結構肋(每 6m 一道,微凸,增加深度感)
            int nRib = (int)(len / 6.0f);
            for (int k = 0; k <= nRib; k++) {
                float rz = t->zFront + (float)k * 6.0f;
                if (rz > t->zBack) break;
                DrawCube((Vector3){ s * 4.35f, 2.75f, rz }, 0.25f, 5.5f, 0.5f, rib);
            }
            // 壁燈(每 8m 一盞,發光黃)
            int nLamps = (int)(len / 8.0f);
            for (int k = 0; k <= nLamps; k++) {
                float lz = t->zFront + (float)k * 8.0f;
                if (lz > t->zBack) break;
                DrawCube((Vector3){ s * 4.25f, 4.0f, lz }, 0.15f, 0.5f, 0.5f, glow);
                // 光暈
                DrawCube((Vector3){ s * 4.1f, 4.0f, lz }, 0.1f, 1.0f, 1.0f,
                         CLITERAL(Color){ 255, 235, 160, 40 });
            }
            // 地面安全黃線(牆腳)
            DrawCube((Vector3){ s * 4.2f, 0.06f, zc }, 0.3f, 0.05f, len, hazard);
        }
        // 天花板
        DrawCube((Vector3){ 0, 5.6f, zc }, 9.8f, 0.4f, len, dark);
        // 天花板燈帶(中心發光條,向下灑光)
        DrawCube((Vector3){ 0, 5.38f, zc }, 0.6f, 0.06f, len, glow);
        // 進出口拱框(兩端)
        for (int e = 0; e < 2; e++) {
            float ez = (e == 0) ? t->zFront : t->zBack;
            DrawCube((Vector3){ -4.6f, 2.75f, ez }, 0.9f, 5.5f, 0.9f, brick);
            DrawCube((Vector3){  4.6f, 2.75f, ez }, 0.9f, 5.5f, 0.9f, brick);
            DrawCube((Vector3){ 0, 5.95f, ez }, 10.1f, 0.7f, 0.9f, brick);
            // 門框內緣微光(入口光環)
            DrawCube((Vector3){ 0, 5.5f, ez }, 8.6f, 0.15f, 0.2f,
                     CLITERAL(Color){ 255, 235, 160, 60 });
        }
    } else {
        // --- 類型1:中央分隔型 ---
        // 中央實心分隔牆(擋中跑道,跳不過去)
        DrawCube((Vector3){ 0, 2.25f, zc }, 1.0f, 4.5f, len, concrete);
        // 分隔牆頂警示黃緣(遠處即可辨認)
        DrawCube((Vector3){ 0, 4.6f, zc }, 1.2f, 0.22f, len, hazard);
        // 分隔牆結構肋(每 6m 一道,增加深度感)
        int nRib = (int)(len / 6.0f);
        for (int k = 0; k <= nRib; k++) {
            float rz = t->zFront + (float)k * 6.0f;
            if (rz > t->zBack) break;
            DrawCube((Vector3){ 0, 2.25f, rz }, 1.15f, 4.5f, 0.4f, rib);
        }
        // 屋頂(兩側開放,只有頂;抬高避免跳躍頂點穿頂)
        DrawCube((Vector3){ 0, 5.6f, zc }, 9.6f, 0.35f, len, dark);
        // 屋頂兩側燈帶(向下灑光)
        for (int s = -1; s <= 1; s += 2) {
            DrawCube((Vector3){ s * 2.6f, 5.4f, zc }, 0.5f, 0.06f, len, glow);
            // 地面安全黃線(分隔牆兩側)
            DrawCube((Vector3){ s * 0.75f, 0.06f, zc }, 0.25f, 0.05f, len, hazard);
        }
        // 進出口拱框(兩端:兩柱+頂梁)
        for (int e = 0; e < 2; e++) {
            float ez = (e == 0) ? t->zFront : t->zBack;
            DrawCube((Vector3){ -4.6f, 2.65f, ez }, 0.7f, 5.3f, 0.7f, brick);
            DrawCube((Vector3){  4.6f, 2.65f, ez }, 0.7f, 5.3f, 0.7f, brick);
            DrawCube((Vector3){ 0, 5.35f, ez }, 10.0f, 0.6f, 0.7f, brick);
            // 分隔牆端部警示柱(黃,遠處即可辨認)
            DrawCube((Vector3){ 0, 2.25f, ez }, 1.1f, 4.5f, 0.75f, hazard);
        }
    }
}

// === 路燈繪製(軌道分隔線上 x=±1.3,純裝飾) ===
static void DrawLamp(const Lamp *l, float playerZ) {
    if (l->z > playerZ + RECYCLE_BEHIND || l->z < playerZ - SPAWN_AHEAD - 10.0f)
        return;

    float x = l->side * 1.3f;
    Color pole = CLITERAL(Color){ 62, 64, 74, 255 };

    // 燈柱
    DrawCube((Vector3){ x, 2.0f, l->z }, 0.14f, 4.0f, 0.14f, pole);
    // 燈罩外殼
    DrawCube((Vector3){ x, 4.1f, l->z }, 0.55f, 0.22f, 0.55f, pole);
    // 燈光(發光黃)
    DrawCube((Vector3){ x, 3.95f, l->z }, 0.45f, 0.12f, 0.45f,
             CLITERAL(Color){ 255, 235, 160, 255 });
    // 光暈(半透明,往下灑)
    DrawCube((Vector3){ x, 3.8f, l->z }, 1.1f, 0.1f, 1.1f,
             CLITERAL(Color){ 255, 235, 160, 45 });
}

// === 建築繪製 ===
// 近景(layer 0):暖黃亮窗(種子決定亮滅)、圓頂/退台/天線/斜頂造型、雪帽
// 遠景(layer 1):藍灰剪影 + 稀疏亮窗,營造天際線層次
static void DrawBuilding(const Building *b, float playerZ) {
    if (b->z > playerZ + RECYCLE_BEHIND ||
        b->z < playerZ - SPAWN_AHEAD - 80.0f) return;

    Color snow = CLITERAL(Color){ 240, 246, 255, 255 };
    Color body = b->color;

    // 主體
    DrawCube((Vector3){ b->x, b->h * 0.5f, b->z }, b->w, b->h, b->d, body);

    // 朝向軌道的一面(窗面)
    float faceX = b->x + (b->x > 0 ? -1.0f : 1.0f) * (b->w * 0.5f + 0.03f);

    if (b->layer == 0) {
        // 近景:窗戶(種子決定哪些亮,暖黃/暗藍)
        int rows = (int)(b->h / 2.4f);
        if (rows > 4) rows = 4;
        for (int row = 0; row < rows; row++) {
            float wy = 1.6f + row * 2.2f;
            if (wy > b->h - 0.8f) break;
            for (int col = 0; col < 3; col++) {
                float wz = b->z + (col - 1) * (b->d * 0.3f);
                int hsh = (b->seed * 73 + row * 31 + col * 17) % 100;
                Color win = (hsh < 45)
                    ? CLITERAL(Color){ 255, 214, 130, 255 }   // 亮著(暖黃)
                    : CLITERAL(Color){ 46, 56, 82, 255 };     // 暗著(深藍)
                DrawCube((Vector3){ faceX, wy, wz }, 0.06f, 1.1f, 1.0f, win);
            }
        }
    } else {
        // 遠景:稀疏小亮窗(剪影中的點點燈火)
        int rows = (int)(b->h / 3.0f);
        if (rows > 5) rows = 5;
        for (int row = 0; row < rows; row++) {
            float wy = 2.0f + row * 2.8f;
            if (wy > b->h - 1.0f) break;
            for (int col = 0; col < 2; col++) {
                int hsh = (b->seed * 41 + row * 13 + col * 7) % 100;
                if (hsh < 30) {
                    float wz = b->z + (col - 0.5f) * (b->d * 0.4f);
                    DrawCube((Vector3){ faceX, wy, wz }, 0.06f, 0.7f, 0.7f,
                             CLITERAL(Color){ 255, 210, 120, 255 });
                }
            }
        }
    }

    // 霓虹直式招牌(近景部分建築,脈動光暈)
    if (b->layer == 0 && (b->seed % 3) == 0) {
        Color neonPal[] = {
            CLITERAL(Color){ 255, 80, 160, 255 },   // 霓虹粉
            CLITERAL(Color){ 80, 230, 255, 255 },   // 霓虹青
            CLITERAL(Color){ 255, 160, 60, 255 },   // 霓虹橘
            CLITERAL(Color){ 120, 255, 140, 255 },  // 霓虹綠
        };
        Color nc = neonPal[b->seed % 4];
        float pulse = 0.5f + 0.5f * sinf(GetTime() * 4.0f + (float)b->seed);
        float ny = b->h * 0.45f + 1.5f;
        float nz = b->z + ((b->seed / 4) % 2 == 0 ? -1.0f : 1.0f) * b->d * 0.25f;
        // 光暈(較大半透明_cube)
        Color glow = nc;
        glow.a = (unsigned char)(40 + 50 * pulse);
        DrawCube((Vector3){ faceX, ny, nz }, 0.5f, 4.2f, 1.6f, glow);
        // 招牌本體(細長亮條)
        Color bar = nc;
        bar.a = (unsigned char)(170 + 85 * pulse);
        DrawCube((Vector3){ faceX, ny, nz }, 0.16f, 3.6f, 1.0f, bar);
        // 招牌頂端圓點
        DrawSphere((Vector3){ faceX, ny + 2.1f, nz }, 0.28f,
                   CLITERAL(Color){ 255, 255, 255,
                                   (unsigned char)(140 + 100 * pulse) });
    }

    // 煙囪 + 白煙(近景部分建築,程序化煙霧)
    if (b->layer == 0 && (b->seed % 4) == 1) {
        float cx = b->x + b->w * 0.22f;
        float cz = b->z - b->d * 0.2f;
        float topY = b->h + 1.0f;
        // 煙囪本體
        DrawCube((Vector3){ cx, b->h + 0.5f, cz }, 0.6f, 1.0f, 0.6f,
                 CLITERAL(Color){ 92, 70, 62, 255 });
        DrawCube((Vector3){ cx, b->h + 1.0f, cz }, 0.72f, 0.16f, 0.72f,
                 CLITERAL(Color){ 70, 52, 46, 255 });
        // 白煙:5 團程序化上升(時間決定,無狀態)
        float t = GetTime();
        for (int i = 0; i < 5; i++) {
            float prog = fmodf(t * 0.55f + (float)i * 0.62f, 1.0f);
            float sy = topY + prog * 4.0f;
            float sx = cx + sinf(t * 0.7f + (float)i * 1.3f) * 0.5f * prog;
            float sr = 0.22f + prog * 0.55f;
            unsigned char sa = (unsigned char)((1.0f - prog) * 85.0f);
            DrawSphere((Vector3){ sx, sy, cz }, sr,
                       CLITERAL(Color){ 225, 230, 240, sa });
        }
    }

    // 屋頂造型
    float roofTop = b->h;
    switch (b->style) {
        case 1: {  // 分段退台(兩層縮小)
            DrawCube((Vector3){ b->x, b->h + 0.8f, b->z },
                     b->w * 0.7f, 1.6f, b->d * 0.7f, body);
            DrawCube((Vector3){ b->x, b->h + 2.0f, b->z },
                     b->w * 0.45f, 1.2f, b->d * 0.45f, body);
            // 各層雪帽
            DrawCube((Vector3){ b->x, b->h + 1.7f, b->z },
                     b->w * 0.72f, 0.2f, b->d * 0.72f, snow);
            DrawCube((Vector3){ b->x, b->h + 2.7f, b->z },
                     b->w * 0.47f, 0.2f, b->d * 0.47f, snow);
            roofTop = b->h + 2.6f;
            break;
        }
        case 2: {  // 圓頂(半球 + 頂端積雪)
            float r = fminf(b->w, b->d) * 0.45f;
            DrawSphere((Vector3){ b->x, b->h, b->z }, r, body);
            DrawSphere((Vector3){ b->x, b->h + r * 0.72f, b->z },
                       r * 0.38f, snow);
            roofTop = b->h + r;
            break;
        }
        case 3: {  // 天線 + 閃爍警示燈
            DrawCube((Vector3){ b->x, b->h + 1.5f, b->z },
                     0.12f, 3.0f, 0.12f,
                     CLITERAL(Color){ 60, 62, 72, 255 });
            float blink = sinf(GetTime() * 3.0f + (float)b->seed) > 0.0f;
            DrawCube((Vector3){ b->x, b->h + 3.1f, b->z }, 0.22f, 0.22f, 0.22f,
                     blink ? CLITERAL(Color){ 255, 70, 60, 255 }
                           : CLITERAL(Color){ 90, 30, 30, 255 });
            roofTop = b->h + 3.0f;
            break;
        }
        case 4: {  // 斜頂(四棱錐 + 雪尖)
            float roofH = 1.8f;
            float r = fmaxf(b->w, b->d) * 0.72f;
            DrawCylinder((Vector3){ b->x, b->h + roofH * 0.5f, b->z },
                         r, 0.0f, roofH, 4,
                         CLITERAL(Color){ 90, 70, 80, 255 });
            DrawCylinder((Vector3){ b->x, b->h + roofH * 0.82f, b->z },
                         r * 0.35f, 0.0f, roofH * 0.36f, 4, snow);
            roofTop = b->h + roofH;
            break;
        }
        default:   // 0:平頂 → 下方加雪帽
            break;
    }

    // 平頂雪帽(非退台/圓頂/斜頂造型)
    if (b->style == 0 || b->style == 3) {
        DrawCube((Vector3){ b->x, b->h + 0.15f, b->z },
                 b->w + 0.3f, 0.3f, b->d + 0.3f, snow);
    }
    (void)roofTop;
}

// === 樹木繪製(軌道兩側雪松:樹幹 + 三層錐形 + 頂雪) ===
static void DrawTree(const Tree *t, float playerZ) {
    if (t->z > playerZ + RECYCLE_BEHIND ||
        t->z < playerZ - SPAWN_AHEAD) return;

    float x = t->side * 8.3f;   // 側牆(x=±7)外側、建築(x>=10.5)內側
    float s = t->scale;
    Color trunk = CLITERAL(Color){ 96, 66, 48, 255 };
    Color pine  = CLITERAL(Color){ 46, 96, 70, 255 };
    Color snow  = CLITERAL(Color){ 240, 246, 255, 255 };

    // 樹幹
    DrawCylinder((Vector3){ x, 0.6f * s, t->z },
                 0.18f * s, 0.14f * s, 1.2f * s, 6, trunk);
    // 三層錐形樹冠
    float y = 1.1f * s;
    for (int i = 0; i < 3; i++) {
        float r = (1.25f - i * 0.33f) * s;
        float h = 1.35f * s;
        DrawCylinder((Vector3){ x, y + h * 0.5f, t->z }, r, 0.0f, h, 8, pine);
        y += h * 0.55f;
    }
    // 樹頂積雪
    DrawCylinder((Vector3){ x, y + 0.22f * s, t->z },
                 0.34f * s, 0.0f, 0.55f * s, 8, snow);
}

void WorldDraw(const World *w, float playerZ) {
    (void)w;

    // 地面
    DrawPlane((Vector3){ 0, 0.0f, playerZ - 40.0f },
              (Vector2){ 60.0f, 200.0f }, COL_GROUND);

    // 三條軌道底
    for (int lane = 0; lane < LANE_COUNT; lane++) {
        float lx = LaneX(lane);
        DrawCube((Vector3){ lx, 0.05f, playerZ - 40.0f },
                 LANE_WIDTH * 0.8f, 0.1f, 200.0f, COL_TRACK);
    }

    // 枕木
    for (int i = 0; i < MAX_TIES; i++) {
        float tz = g_ties[i].z;
        if (tz < playerZ + RECYCLE_BEHIND && tz > playerZ - SPAWN_AHEAD) {
            DrawCube((Vector3){ 0, 0.12f, tz },
                     LANE_WIDTH * 3.0f + 1.0f, 0.12f, 0.5f, COL_RAIL);
        }
    }

    // 鐵軌
    for (int lane = 0; lane < LANE_COUNT; lane++) {
        float lx = LaneX(lane);
        float railOffset = LANE_WIDTH * 0.35f;
        DrawCube((Vector3){ lx - railOffset, 0.18f, playerZ - 40.0f },
                 0.12f, 0.12f, 200.0f,
                 CLITERAL(Color){ 180, 180, 190, 255 });
        DrawCube((Vector3){ lx + railOffset, 0.18f, playerZ - 40.0f },
                 0.12f, 0.12f, 200.0f,
                 CLITERAL(Color){ 180, 180, 190, 255 });
    }

    // 地鐵道具(牆/柱/橫梁/拱門)
    for (int i = 0; i < MAX_PROPS; i++) {
        DrawProp(&g_props[i], playerZ);
    }

    // 隧道區段(兩種類型)
    for (int i = 0; i < MAX_TUNNELS; i++) {
        DrawTunnel(&g_tunnels[i], playerZ);
    }

    // 路燈(軌道分隔線上)
    for (int i = 0; i < MAX_LAMPS; i++) {
        DrawLamp(&g_lamps[i], playerZ);
    }

    // 遠景天際線(先畫,在後方)
    for (int i = NEAR_BUILDINGS; i < MAX_BUILDINGS; i++) {
        DrawBuilding(&g_buildings[i], playerZ);
    }
    // 近景建築(兩旁,含窗/圓頂/雪帽)
    for (int i = 0; i < NEAR_BUILDINGS; i++) {
        DrawBuilding(&g_buildings[i], playerZ);
    }
    // 樹木(軌道兩側雪松)
    for (int i = 0; i < MAX_TREES; i++) {
        DrawTree(&g_trees[i], playerZ);
    }
}

// Lighting 保留(目前使用 raylib 預設光照)
void WorldSetupLighting(void) {
}

// === 2D 天空(冬夜漸層 + 極光 + 月亮 + 星星 + 流星),於 BeginMode3D 前繪製 ===

// 極光簾幕:多條波浪狀垂直漸層光帶(綠/青/紫),緩慢飄動
static void DrawAurora(float t) {
    struct Band {
        Color top, bot;
        float yBase, amp, freq, speed, phase, height;
    } bands[3] = {
        { CLITERAL(Color){ 90, 255, 190, 255 }, CLITERAL(Color){ 40, 200, 255, 255 },
          0.10f, 34.0f, 0.0075f, 0.55f, 0.0f, 150.0f },
        { CLITERAL(Color){ 130, 255, 210, 255 }, CLITERAL(Color){ 90, 170, 255, 255 },
          0.17f, 44.0f, 0.0058f, 0.38f, 2.1f, 190.0f },
        { CLITERAL(Color){ 210, 130, 255, 255 }, CLITERAL(Color){ 255, 110, 190, 255 },
          0.06f, 26.0f, 0.0100f, 0.72f, 4.2f, 120.0f },
    };
    float step = 8.0f;
    for (int b = 0; b < 3; b++) {
        for (float x = 0; x < SCREEN_WIDTH; x += step) {
            float w1 = sinf(x * bands[b].freq + t * bands[b].speed + bands[b].phase);
            float w2 = sinf(x * bands[b].freq * 2.3f - t * bands[b].speed * 1.35);
            float yTop = SCREEN_HEIGHT * bands[b].yBase
                       + w1 * bands[b].amp + w2 * bands[b].amp * 0.35f;
            float h = bands[b].height + w1 * 45.0f;
            // 簾幕亮度隨波浪起伏(有流動感)
            float glow = 0.5f + 0.5f * (w1 * 0.6f + w2 * 0.4f);
            Color top = bands[b].top;
            top.a = (unsigned char)(40 + 70 * glow);
            Color bot = bands[b].bot;
            bot.a = 0;
            DrawRectangleGradientV((int)x, (int)yTop, (int)step + 1, (int)h, top, bot);
        }
    }
}

// 流星狀態(於 WorldUpdateSnow 更新,此處繪製)
static bool g_shootActive = false;
static float g_shootX, g_shootY, g_shootVX, g_shootVY, g_shootLife;
static float g_shootTimer = 2.5f;

static void DrawShootingStar(void) {
    if (!g_shootActive) return;
    // 拖尾(從尾部到頭部,漸亮)
    float tx = g_shootX - g_shootVX * 0.16f;
    float ty = g_shootY - g_shootVY * 0.16f;
    unsigned char a = (unsigned char)(255 * fmaxf(g_shootLife, 0.0f));
    DrawLineEx((Vector2){ tx, ty }, (Vector2){ g_shootX, g_shootY },
               2.5f, CLITERAL(Color){ 255, 255, 255, a });
    DrawCircle((int)g_shootX, (int)g_shootY, 2.6f,
               CLITERAL(Color){ 255, 255, 255, a });
}

void WorldDrawSky(void) {
    // 垂直漸層:頂端深藍 → 地平線微亮
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
        CLITERAL(Color){ 10, 16, 42, 255 },
        CLITERAL(Color){ 76, 94, 136, 255 });

    float t = GetTime();

    // 極光(在星星後方,先畫)
    DrawAurora(t);

    // 流星
    DrawShootingStar();

    // 月亮(右上,柔光暈)
    float mx = SCREEN_WIDTH * 0.78f;
    float my = SCREEN_HEIGHT * 0.16f;
    DrawCircle((int)mx, (int)my, 52.0f, CLITERAL(Color){ 235, 240, 250, 30 });
    DrawCircle((int)mx, (int)my, 34.0f, CLITERAL(Color){ 235, 240, 250, 255 });
    // 月亮陰影( crescent 感 )
    DrawCircle((int)(mx + 12.0f), (int)(my - 6.0f), 30.0f,
               CLITERAL(Color){ 20, 28, 58, 255 });

    // 星星(確定性偽隨機分佈 + 閃爍)
    for (int i = 0; i < 70; i++) {
        int sx = (i * 1973 + 101) % SCREEN_WIDTH;
        int sy = (i * 911 + 37) % (SCREEN_HEIGHT / 2);
        float tw = 0.5f + 0.5f * sinf(t * 1.8f + (float)i * 1.7f);
        DrawCircle(sx, sy, 1.2f + tw * 0.8f,
                   CLITERAL(Color){ 255, 255, 255,
                                    (unsigned char)(90 + 130 * tw) });
    }
}

// === 2D 飄雪(視差雙層:遠層小/慢/淡,近層大/快/亮),於 EndMode3D 後繪製 ===
#define MAX_SNOW 170
typedef struct Snowflake {
    float x, y;        // 螢幕座標
    float spd;         // 下落速度
    float sway;        // 搖曳幅度
    float phase;       // 搖曳相位
    float size;        // 雪花大小
    int layer;         // 0=遠(小慢淡) / 1=近(大快亮)
} Snowflake;

static Snowflake g_snow[MAX_SNOW];
static bool g_snowInited = false;

// 初始化單一雪花(layer 決定大小/速度/透明度)
static void InitSnowflake(Snowflake *f, int layer) {
    f->layer = layer;
    f->x = (float)GetRandomValue(0, SCREEN_WIDTH - 1);
    f->y = (float)GetRandomValue(0, SCREEN_HEIGHT - 1);
    if (layer == 0) {   // 遠層:小、慢、淡
        f->spd = 22.0f + (float)GetRandomValue(0, 30);
        f->sway = 6.0f + (float)GetRandomValue(0, 14);
        f->size = 0.9f + (float)GetRandomValue(0, 10) / 10.0f;
    } else {            // 近層:大、快、亮
        f->spd = 70.0f + (float)GetRandomValue(0, 110);
        f->sway = 16.0f + (float)GetRandomValue(0, 34);
        f->size = 2.2f + (float)GetRandomValue(0, 30) / 10.0f;
    }
    f->phase = (float)GetRandomValue(0, 628) / 100.0f;
}

void WorldUpdateSnow(float dt) {
    if (!g_snowInited) {
        for (int i = 0; i < MAX_SNOW; i++) {
            // 前 60% 遠層、後 40% 近層
            InitSnowflake(&g_snow[i], (i < MAX_SNOW * 3 / 5) ? 0 : 1);
        }
        g_snowInited = true;
    }
    float t = GetTime();
    for (int i = 0; i < MAX_SNOW; i++) {
        Snowflake *f = &g_snow[i];
        f->y += f->spd * dt;
        f->x += sinf(t * 1.4f + f->phase) * f->sway * dt;
        // 超出畫面 → 回頂部/對側
        if (f->y > SCREEN_HEIGHT + 4.0f) {
            f->y = -4.0f;
            f->x = (float)GetRandomValue(0, SCREEN_WIDTH - 1);
        }
        if (f->x < -4.0f) f->x = (float)SCREEN_WIDTH;
        if (f->x > SCREEN_WIDTH + 4.0f) f->x = 0.0f;
    }

    // --- 流星更新 ---
    if (!g_shootActive) {
        g_shootTimer -= dt;
        if (g_shootTimer <= 0.0f) {
            g_shootActive = true;
            g_shootX = (float)GetRandomValue(0, SCREEN_WIDTH);
            g_shootY = (float)GetRandomValue(0, SCREEN_HEIGHT / 3);
            // 往斜下方飛(左下或右下)
            float dir = (GetRandomValue(0, 1) == 0) ? -1.0f : 1.0f;
            g_shootVX = dir * (500.0f + (float)GetRandomValue(0, 300));
            g_shootVY = 220.0f + (float)GetRandomValue(0, 120);
            g_shootLife = 1.0f;
        }
    } else {
        g_shootX += g_shootVX * dt;
        g_shootY += g_shootVY * dt;
        g_shootLife -= dt * 1.1f;
        if (g_shootLife <= 0.0f || g_shootX < -50 || g_shootX > SCREEN_WIDTH + 50
            || g_shootY > SCREEN_HEIGHT) {
            g_shootActive = false;
            g_shootTimer = (float)GetRandomValue(25, 70) / 10.0f;  // 下次 2.5~7 秒
        }
    }
}

void WorldDrawSnow(void) {
    // 遠層(先畫,較淡)
    for (int i = 0; i < MAX_SNOW; i++) {
        if (g_snow[i].layer != 0) continue;
        DrawCircle((int)g_snow[i].x, (int)g_snow[i].y, g_snow[i].size,
                   CLITERAL(Color){ 255, 255, 255, 120 });
    }
    // 近層(後畫,較亮較大)
    for (int i = 0; i < MAX_SNOW; i++) {
        if (g_snow[i].layer != 1) continue;
        DrawCircle((int)g_snow[i].x, (int)g_snow[i].y, g_snow[i].size,
                   CLITERAL(Color){ 255, 255, 255, 225 });
    }
}

// === 螢幕疊加特效:暗角 + 高速速度線(飄雪後、HUD 前呼叫) ===
void WorldDrawOverlay(float speedRatio) {
    float cx = SCREEN_WIDTH * 0.5f;
    float cy = SCREEN_HEIGHT * 0.5f;

    // --- 暗角(四邊漸層壓暗,聚焦畫面中心) ---
    Color dark = CLITERAL(Color){ 2, 4, 14, 255 };
    Color clear = CLITERAL(Color){ 2, 4, 14, 0 };
    int bandV = (int)(SCREEN_HEIGHT * 0.16f);
    int bandH = (int)(SCREEN_WIDTH * 0.10f);
    Color tA = dark; tA.a = 105;
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, bandV, tA, clear);
    Color bA = dark; bA.a = 130;
    DrawRectangleGradientV(0, SCREEN_HEIGHT - bandV, SCREEN_WIDTH, bandV, bA, clear);
    Color lA = dark; lA.a = 85;
    DrawRectangleGradientH(0, 0, bandH, SCREEN_HEIGHT, lA, clear);
    Color rA = dark; rA.a = 85;
    DrawRectangleGradientH(SCREEN_WIDTH - bandH, 0, bandH, SCREEN_HEIGHT, clear, rA);

    // --- 速度線(徑向放射,隨速度顯現;橢圓分佈配合消失點) ---
    if (speedRatio < 0.12f) return;
    float t = GetTime();
    const int n = 26;
    for (int i = 0; i < n; i++) {
        float ang = (float)i / (float)n * 6.28318f;
        float ph = fmodf(t * (1.5f + speedRatio * 2.5f) + (float)i * 0.37f, 1.0f);
        float r0 = 130.0f + ph * 430.0f;
        float r1 = r0 + 55.0f + speedRatio * 130.0f;
        float a = (1.0f - ph) * speedRatio * 150.0f;
        Vector2 p0 = { cx + cosf(ang) * r0, cy + sinf(ang) * r0 * 0.62f };
        Vector2 p1 = { cx + cosf(ang) * r1, cy + sinf(ang) * r1 * 0.62f };
        DrawLineEx(p0, p1, 1.6f,
                   CLITERAL(Color){ 205, 225, 255, (unsigned char)a });
    }
}

// === 保安 + 警犬追逐 ===
// 跟在玩家後方(+z 側)奔跑,跟隨玩家換跑道(平滑跟隨)
void WorldDrawChase(float playerZ, float playerX, float chaseTimer) {
    (void)chaseTimer;
    float t = GetTime();

    // 追逐距離:時間越多離玩家越遠(剛開始較遠,逐漸逼近)
    float behind = 3.0f + chaseTimer * 0.8f;
    float gz = playerZ + behind;          // 保安 z(玩家後方)
    float bob = sinf(t * 14.0f) * 0.08f;  // 跑步上下震動
    float swing = sinf(t * 14.0f);        // 四肢擺動

    Color uniform = CLITERAL(Color){ 40, 60, 130, 255 };   // 深藍制服
    Color skin    = CLITERAL(Color){ 230, 190, 150, 255 };
    Color cap     = CLITERAL(Color){ 30, 45, 95, 255 };

    // --- 保安 ---
    // 平滑跟隨玩家換跑道:靜態變數記錄目前 x,朝玩家 x 插值(延遲感)
    static float chaseX = 0.0f;
    static bool chaseXInit = false;
    if (!chaseXInit) { chaseX = playerX; chaseXInit = true; }
    // 新追逐開始(chaseTimer 接近最大值)時直接對準玩家跑道
    if (chaseTimer > 3.9f) chaseX = playerX;
    // 朝玩家 x 平滑移動(每幀約 12% 逼近,換道時有跟隨感)
    chaseX += (playerX - chaseX) * 0.12f;
    float gx = chaseX;  // 保安 x(跟隨玩家跑道)
    // 頭
    DrawCube((Vector3){ gx, 1.55f + bob, gz }, 0.5f, 0.5f, 0.5f, skin);
    // 大蓋帽
    DrawCube((Vector3){ gx, 1.85f + bob, gz }, 0.6f, 0.18f, 0.6f, cap);
    DrawCube((Vector3){ gx, 1.78f + bob, gz - 0.38f }, 0.5f, 0.08f, 0.25f, cap);
    // 軀幹
    DrawCube((Vector3){ gx, 0.95f + bob, gz }, 0.85f, 0.9f, 0.5f, uniform);
    // 雙腿(擺動)
    DrawCube((Vector3){ gx - 0.2f, 0.35f + bob, gz + swing * 0.25f },
             0.25f, 0.7f, 0.25f, cap);
    DrawCube((Vector3){ gx + 0.2f, 0.35f + bob, gz - swing * 0.25f },
             0.25f, 0.7f, 0.25f, cap);
    // 雙臂(前伸追捕姿勢)
    DrawCube((Vector3){ gx - 0.5f, 1.1f + bob, gz - 0.3f },
             0.2f, 0.55f, 0.2f, uniform);
    DrawCube((Vector3){ gx + 0.5f, 1.1f + bob, gz - 0.3f },
             0.2f, 0.55f, 0.2f, uniform);

    // --- 警犬(保安前方,棕褐色) ---
    float dz = gz - 1.6f;   // 狗在保安與玩家之間
    float dbob = sinf(t * 16.0f + 1.0f) * 0.06f;
    Color dogBody = CLITERAL(Color){ 150, 100, 60, 255 };
    Color dogDark = CLITERAL(Color){ 100, 65, 40, 255 };
    // 身體(橫向)
    DrawCube((Vector3){ gx + 0.4f, 0.55f + dbob, dz },
             0.45f, 0.45f, 1.0f, dogBody);
    // 頭(朝玩家方向 -z)
    DrawCube((Vector3){ gx + 0.4f, 0.75f + dbob, dz - 0.6f },
             0.35f, 0.35f, 0.4f, dogDark);
    // 四肢(擺動)
    DrawCube((Vector3){ gx + 0.25f, 0.2f + dbob, dz + 0.35f + swing * 0.2f },
             0.12f, 0.4f, 0.12f, dogDark);
    DrawCube((Vector3){ gx + 0.55f, 0.2f + dbob, dz - 0.35f - swing * 0.2f },
             0.12f, 0.4f, 0.12f, dogDark);
    // 尾巴
    DrawCube((Vector3){ gx + 0.4f, 0.75f + dbob, dz + 0.55f },
             0.1f, 0.1f, 0.35f, dogDark);
}