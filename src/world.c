// world.c - 世界環境實作(地鐵風格)
// 元素:地面、軌道、枕木、側牆(塗鴉)、柱、橫梁+吊燈、隧道拱門、兩旁建築
#include "world.h"
#include <stdlib.h>
#include <math.h>

// === 環境物件池 ===
#define MAX_BUILDINGS 36
#define MAX_TIES      80
#define TIE_SPACING   2.5f
#define BUILDING_SPACING 14.0f

// === 地鐵道具池(側牆/柱/橫梁/拱門) ===
#define MAX_PROPS 200
#define PROP_SPACING 4.0f

typedef enum {
    PROP_WALL = 0,    // 側牆區段(兩側各一片)
    PROP_PILLAR,      // 支撐柱(單側)
    PROP_GANTRY,      // 橫梁 + 吊燈
    PROP_ARCH,        // 隧道拱門
    PROP_XMAS_TREE,   // 耶誕樹(側邊)
    PROP_CANDY,       // 糖果拐杖(側邊)
    PROP_GIFT,        // 禮物盒(側邊)
    PROP_XMAS_LIGHTS  // 橫跨軌道的彩燈串
} PropType;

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
} Building;

static Building g_buildings[MAX_BUILDINGS];
static Tie      g_ties[MAX_TIES];
static Prop     g_props[MAX_PROPS];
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

static Color RandomBuildingColor(void) {
    Color palette[] = {
        CLITERAL(Color){ 255, 150, 120, 255 },  // 珊瑚
        CLITERAL(Color){ 130, 190, 240, 255 },  // 天藍
        CLITERAL(Color){ 160, 220, 150, 255 },  // 草綠
        CLITERAL(Color){ 240, 180, 220, 255 },  // 櫻粉
        CLITERAL(Color){ 250, 210, 130, 255 },  // 奶油
        CLITERAL(Color){ 190, 160, 240, 255 },  // 薰衣草
    };
    int n = (int)(sizeof(palette) / sizeof(palette[0]));
    return palette[GetRandomValue(0, n - 1)];
}

static void InitBuilding(Building *b, float z, int side) {
    b->z = z;
    float dist = 9.0f + (float)GetRandomValue(0, 4);
    b->x = side * dist;
    b->w = 4.0f + (float)GetRandomValue(0, 3);
    b->h = 6.0f + (float)GetRandomValue(0, 10);
    b->d = 6.0f + (float)GetRandomValue(0, 4);
    b->color = RandomBuildingColor();
}

// 依計數決定道具類型(每 10 個區段一個循環,含耶誕裝飾)
static void AssignProp(Prop *p, float z) {
    int slot = g_propCounter % 10;
    g_propCounter++;
    p->z = z;
    p->color = RandomWallColor();
    p->side = (GetRandomValue(0, 1) == 0) ? -1 : 1;

    if (slot == 0) {
        p->type = PROP_ARCH;
    } else if (slot == 2) {
        p->type = PROP_XMAS_TREE;
    } else if (slot == 4) {
        p->type = PROP_CANDY;
    } else if (slot == 5) {
        p->type = PROP_GANTRY;
    } else if (slot == 6) {
        p->type = PROP_GIFT;
    } else if (slot == 8) {
        p->type = PROP_XMAS_LIGHTS;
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

    for (int i = 0; i < MAX_TIES; i++) {
        g_ties[i].z = -(float)i * TIE_SPACING;
    }

    for (int i = 0; i < MAX_BUILDINGS; i++) {
        int side = (i % 2 == 0) ? -1 : 1;
        float z = -(float)(i / 2) * BUILDING_SPACING;
        InitBuilding(&g_buildings[i], z, side);
    }

    // 道具池:往前鋪
    g_propCounter = 0;
    for (int i = 0; i < MAX_PROPS; i++) {
        float z = -(float)i * PROP_SPACING;
        AssignProp(&g_props[i], z);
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
static float MinZBuilding(void) {
    float m = g_buildings[0].z;
    for (int i = 1; i < MAX_BUILDINGS; i++)
        if (g_buildings[i].z < m) m = g_buildings[i].z;
    return m;
}

void WorldUpdate(World *w, float playerZ, float playerX, float dt) {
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

    // 建築回收
    for (int i = 0; i < MAX_BUILDINGS; i++) {
        if (g_buildings[i].z > playerZ + RECYCLE_BEHIND) {
            int side = (GetRandomValue(0, 1) == 0) ? -1 : 1;
            InitBuilding(&g_buildings[i], MinZBuilding() - BUILDING_SPACING, side);
        }
    }

    // 道具回收
    for (int i = 0; i < MAX_PROPS; i++) {
        if (g_props[i].z > playerZ + RECYCLE_BEHIND) {
            AssignProp(&g_props[i], MinZProp() - PROP_SPACING);
        }
    }

    // 攝影機跟隨
    w->camera.position = (Vector3){ playerX * 0.4f, 5.5f, playerZ + 9.0f };
    w->camera.target   = (Vector3){ playerX * 0.2f, 1.5f, playerZ - 6.0f };
}

// 繪製單個道具
static void DrawProp(const Prop *p, float playerZ) {
    if (p->z > playerZ + RECYCLE_BEHIND || p->z < playerZ - SPAWN_AHEAD - 10.0f)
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
            // 隧道拱門:兩柱 + 頂梁(鮮紅磚)
            Color arch = CLITERAL(Color){ 210, 80, 70, 255 };
            DrawCube((Vector3){ -6.2f, 4.0f, p->z }, 1.4f, 8.0f, 1.4f, arch);
            DrawCube((Vector3){  6.2f, 4.0f, p->z }, 1.4f, 8.0f, 1.4f, arch);
            DrawCube((Vector3){ 0, 8.4f, p->z }, 13.8f, 1.4f, 1.4f, arch);
            break;
        }
        case PROP_XMAS_TREE: {
            // 耶誕樹:樹幹 + 三層樹冠 + 金色樹星 + 彩燈球
            float tx = p->side * 6.3f;
            DrawCube((Vector3){ tx, 0.5f, p->z }, 0.4f, 1.0f, 0.4f,
                     CLITERAL(Color){ 110, 75, 45, 255 });          // 樹幹
            DrawCube((Vector3){ tx, 1.4f, p->z }, 2.2f, 1.2f, 2.2f, COL_XMAS_GREEN);
            DrawCube((Vector3){ tx, 2.4f, p->z }, 1.6f, 1.0f, 1.6f, COL_XMAS_GREEN);
            DrawCube((Vector3){ tx, 3.3f, p->z }, 1.0f, 0.9f, 1.0f, COL_XMAS_GREEN);
            DrawCube((Vector3){ tx, 4.0f, p->z }, 0.35f, 0.35f, 0.35f, COL_XMAS_GOLD); // 樹星
            // 彩燈球(紅/金/藍,固定分佈)
            Color bulbs[3] = {
                COL_XMAS_RED, COL_XMAS_GOLD,
                CLITERAL(Color){ 90, 150, 255, 255 },
            };
            for (int b = 0; b < 3; b++) {
                float by = 1.2f + b * 0.9f;
                float bw = 1.1f - b * 0.35f;
                DrawCube((Vector3){ tx - bw, by, p->z - bw }, 0.18f, 0.18f, 0.18f, bulbs[b]);
                DrawCube((Vector3){ tx + bw, by + 0.3f, p->z + bw }, 0.18f, 0.18f, 0.18f, bulbs[(b + 1) % 3]);
            }
            break;
        }
        case PROP_CANDY: {
            // 糖果拐杖:白底紅紋立桿 + 頂端彎鉤
            float cx = p->side * 5.0f;
            Color red = COL_XMAS_RED;
            for (int s = 0; s < 5; s++) {
                // 立桿(紅白相間)
                Color c = (s % 2 == 0) ? COL_SNOW : red;
                DrawCube((Vector3){ cx, 0.3f + s * 0.6f, p->z },
                         0.28f, 0.6f, 0.28f, c);
            }
            // 彎鉤(朝軌道側,3 段)
            float dir = -p->side;
            DrawCube((Vector3){ cx + dir * 0.3f, 3.2f, p->z }, 0.28f, 0.28f, 0.28f, red);
            DrawCube((Vector3){ cx + dir * 0.6f, 3.05f, p->z }, 0.28f, 0.28f, 0.28f, COL_SNOW);
            DrawCube((Vector3){ cx + dir * 0.7f, 2.75f, p->z }, 0.28f, 0.28f, 0.28f, red);
            break;
        }
        case PROP_GIFT: {
            // 禮物盒:盒身 + 十字緞帶 + 蝴蝶結
            float gx = p->side * 6.0f;
            Color boxColors[3] = { COL_XMAS_RED, COL_XMAS_GREEN,
                                   CLITERAL(Color){ 80, 130, 230, 255 } };
            int gi = (int)fabsf(p->z * 7.0f) % 3;   // 依位置選色
            Color box = boxColors[gi];
            DrawCube((Vector3){ gx, 0.35f, p->z }, 0.9f, 0.7f, 0.9f, box);
            // 緞帶(金色十字)
            DrawCube((Vector3){ gx, 0.36f, p->z }, 0.95f, 0.72f, 0.22f, COL_XMAS_GOLD);
            DrawCube((Vector3){ gx, 0.36f, p->z }, 0.22f, 0.72f, 0.95f, COL_XMAS_GOLD);
            // 蝴蝶結
            DrawCube((Vector3){ gx, 0.78f, p->z }, 0.3f, 0.15f, 0.3f, COL_XMAS_GOLD);
            break;
        }
        case PROP_XMAS_LIGHTS: {
            // 橫跨軌道的彩燈串(垂掛弧線 + 發光燈泡)
            Color bulbs[4] = {
                COL_XMAS_RED, COL_XMAS_GOLD, COL_XMAS_GREEN,
                CLITERAL(Color){ 90, 150, 255, 255 },
            };
            for (int b = 0; b < 9; b++) {
                float bx = -6.4f + b * 1.6f;
                // 懸垂弧線(中間低兩端高)
                float sag = 0.9f - 0.55f * (1.0f - fabsf(bx) / 6.4f);
                float by = 6.6f - sag;
                DrawCube((Vector3){ bx, by, p->z }, 0.22f, 0.22f, 0.22f, bulbs[b % 4]);
                // 燈泡光暈
                Color glow = bulbs[b % 4];
                glow.a = 45;
                DrawCube((Vector3){ bx, by, p->z }, 0.5f, 0.5f, 0.5f, glow);
            }
            break;
        }
    }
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

    // 建築(兩旁,含窗)
    for (int i = 0; i < MAX_BUILDINGS; i++) {
        float bz = g_buildings[i].z;
        if (bz < playerZ + RECYCLE_BEHIND && bz > playerZ - SPAWN_AHEAD - 20.0f) {
            Building *b = &g_buildings[i];
            DrawCube((Vector3){ b->x, b->h * 0.5f, b->z },
                     b->w, b->h, b->d, b->color);
            // 屋頂 + 積雪
            DrawCube((Vector3){ b->x, b->h + 0.3f, b->z },
                     b->w + 0.4f, 0.6f, b->d + 0.4f,
                     CLITERAL(Color){ 80, 80, 90, 255 });
            DrawCube((Vector3){ b->x, b->h + 0.65f, b->z },
                     b->w + 0.5f, 0.15f, b->d + 0.5f, COL_SNOW);
            // 窗(朝向軌道的一面,2 排 x 3 欄,耶誕夜暖光)
            float faceX = b->x + (b->x > 0 ? -1 : 1) * (b->w * 0.5f + 0.02f);
            Color win = CLITERAL(Color){ 255, 214, 120, 255 };
            for (int row = 0; row < 2; row++) {
                float wy = b->h * 0.4f + row * 2.2f;
                for (int col = 0; col < 3; col++) {
                    float wz = b->z + (col - 1) * (b->d * 0.3f);
                    DrawCube((Vector3){ faceX, wy, wz },
                             0.05f, 1.0f, 1.0f, win);
                }
            }
        }
    }
}

// Lighting 保留(目前使用 raylib 預設光照)
void WorldSetupLighting(void) {
}

// === 保安 + 警犬追逐 ===
// 跟在玩家後方(+z 側)奔跑,chaseTimer 剩餘時間越少跑得越近(緊張感)
void WorldDrawChase(float playerZ, float chaseTimer) {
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
    float gx = 0.0f;  // 大致追在中間跑道後方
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