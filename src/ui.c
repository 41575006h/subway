// ui.c - 使用者介面實作(3D 場景封面 + 遊戲中 HUD)
#include "ui.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

// === 字型支援:嘗試載入系統中文字型,失敗則用預設字型 + 英文 ===
static Font g_font = { 0 };
static bool g_fontTried = false;
static bool g_useChinese = false;

static void EnsureFont(void) {
    if (g_fontTried) return;
    g_fontTried = true;

    // Windows 常見中文字型(繁體優先)
    const char *candidates[] = {
        "C:/Windows/Fonts/msjh.ttc",    // 微軟正黑體(繁體)
        "C:/Windows/Fonts/msyh.ttc",    // 微軟雅黑
        "C:/Windows/Fonts/simhei.ttf",  // 黑體
        "C:/Windows/Fonts/simsun.ttc",  // 宋體
    };
    int n = sizeof(candidates) / sizeof(candidates[0]);
    for (int i = 0; i < n; i++) {
        Font f = LoadFont(candidates[i]);
        if (f.texture.id > 0) {
            g_font = f;
            g_useChinese = true;
            return;
        }
    }
    // 載入失敗,使用 raylib 預設字型(僅英文)
}

// 智慧繪製文字:有中文字型用中文,否則用英文
static void DrawTextSmart(const char *zh, const char *en,
                          int x, int y, int fontSize, Color color) {
    EnsureFont();
    if (g_useChinese) {
        DrawTextEx(g_font, zh, (Vector2){ (float)x, (float)y },
                   fontSize, 2, color);
    } else {
        DrawText(en, x, y, fontSize, color);
    }
}

// 數字文字(都用預設字型,確保數字正常)
static void DrawNumber(int x, int y, int fontSize, Color color, const char *fmt, ...) {
    char buf[64];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    DrawText(buf, x, y, fontSize, color);
}

// 畫一個半透明面板
static void DrawPanel(int x, int y, int w, int h, Color bg) {
    DrawRectangleRounded((Rectangle){ (float)x, (float)y, (float)w, (float)h },
                         0.1f, 8, bg);
}

// 帶陰影/描邊的文字(封面標題用)
static void DrawTextOutlined(int x, int y, const char *text, int fontSize, Color color) {
    int offsets[8][2] = {{-2,-2},{2,-2},{-2,2},{2,2},{-3,0},{3,0},{0,-3},{0,3}};
    for (int i = 0; i < 8; i++)
        DrawText(text, x + offsets[i][0], y + offsets[i][1], fontSize,
                 CLITERAL(Color){ 0, 0, 0, 160 });
    DrawText(text, x, y, fontSize, color);
}

static void DrawTextCentered(int y, const char *text, int fontSize, Color color) {
    int w = MeasureText(text, fontSize);
    DrawTextOutlined((SCREEN_WIDTH - w) / 2, y, text, fontSize, color);
}

// ===== 封面 3D 場景(Subway Surfers 風格 - 豔麗版) =====
// 漸層天空、太陽、飄雲、飛鳥、豔麗火車、漂浮金幣、花叢、奔跑角色

#define MENU_TREE_COUNT  18
#define MENU_TRAIN_COUNT 10
#define MENU_COIN_COUNT  10
#define MENU_CLOUD_COUNT 7
#define MENU_BIRD_COUNT  5
#define MENU_FLOWER_COUNT 20

typedef struct {
    float x, z;
    Color leaf;
    int kind; // 0=方塊樹 1=層疊樹 2=圓樹
} MenuTree;

typedef struct {
    float x, z;
    Color body;
    int kind; // 0=火車 1=貨櫃
} MenuTrain;

typedef struct {
    float x, y, z;
} MenuCoin;

typedef struct {
    float x, y, z;
    Color color;
    int kind; // 0=紅 1=黃 2=紫 3=藍
} MenuFlower;

static MenuTree    g_menuTrees[MENU_TREE_COUNT];
static MenuTrain   g_menuTrains[MENU_TRAIN_COUNT];
static MenuCoin    g_menuCoins[MENU_COIN_COUNT];
static MenuFlower  g_menuFlowers[MENU_FLOWER_COUNT];
static bool        g_menuInit = false;
static Camera      g_menuCam = { 0 };

static void MenuInitScene(void) {
    if (g_menuInit) return;
    g_menuInit = true;

    // 選單相機:在角色後上方,往 -z 看(更近、更有臨場感)
    g_menuCam.position = (Vector3){ 0.0f, 3.8f, 9.0f };
    g_menuCam.target   = (Vector3){ 0.0f, 1.5f, -15.0f };
    g_menuCam.up       = (Vector3){ 0.0f, 1.0f, 0.0f };
    g_menuCam.fovy     = 68.0f;
    g_menuCam.projection = CAMERA_PERSPECTIVE;

    // 樹木(更多、更密、更多樣)
    Color leaves[4] = {
        CLITERAL(Color){ 76, 175, 80, 255 },    // 鮮綠
        CLITERAL(Color){ 139, 195, 74, 255 },   // 亮綠
        CLITERAL(Color){ 255, 235, 59, 255 },   // 黃(秋樹)
        CLITERAL(Color){ 46, 125, 50, 255 }     // 深綠
    };
    for (int i = 0; i < MENU_TREE_COUNT; i++) {
        float side = (i % 2 == 0) ? -1.0f : 1.0f;
        g_menuTrees[i].x = side * (7.0f + (i % 4) * 1.8f);
        g_menuTrees[i].z = -3.0f - i * 5.5f;
        g_menuTrees[i].leaf = leaves[i % 4];
        g_menuTrees[i].kind = i % 3;
    }

    // 火車/貨櫃(更多、更豔)
    Color trainColors[6] = {
        CLITERAL(Color){ 33, 150, 243, 255 },   // 藍
        CLITERAL(Color){ 255, 152, 0, 255 },    // 橘
        CLITERAL(Color){ 244, 67, 54, 255 },    // 紅
        CLITERAL(Color){ 0, 150, 136, 255 },    // 青
        CLITERAL(Color){ 156, 39, 176, 255 },   // 紫
        CLITERAL(Color){ 255, 235, 59, 255 }    // 黃
    };
    for (int i = 0; i < MENU_TRAIN_COUNT; i++) {
        float side = (i % 2 == 0) ? -1.0f : 1.0f;
        g_menuTrains[i].x = side * (5.0f + (i % 2) * 0.5f);
        g_menuTrains[i].z = -8.0f - i * 9.0f;
        g_menuTrains[i].body = trainColors[i % 6];
        g_menuTrains[i].kind = (i % 4 == 3) ? 1 : 0;
    }

    // 漂浮金幣(在軌道上方飛舞)
    for (int i = 0; i < MENU_COIN_COUNT; i++) {
        g_menuCoins[i].x = ((i % 3) - 1) * 2.2f;
        g_menuCoins[i].y = 2.0f + (i % 3) * 0.6f;
        g_menuCoins[i].z = -5.0f - i * 4.5f;
    }

    // 花叢(草地上的點綴)
    Color flowerColors[4] = {
        CLITERAL(Color){ 244, 67, 54, 255 },    // 紅
        CLITERAL(Color){ 255, 235, 59, 255 },   // 黃
        CLITERAL(Color){ 156, 39, 176, 255 },   // 紫
        CLITERAL(Color){ 33, 150, 243, 255 }    // 藍
    };
    for (int i = 0; i < MENU_FLOWER_COUNT; i++) {
        float side = (i % 2 == 0) ? -1.0f : 1.0f;
        g_menuFlowers[i].x = side * (6.0f + (i % 5) * 2.0f);
        g_menuFlowers[i].y = 0.15f;
        g_menuFlowers[i].z = -2.0f - i * 4.0f;
        g_menuFlowers[i].color = flowerColors[i % 4];
        g_menuFlowers[i].kind = i % 4;
    }
}

// ===== 2D 天空效果(在 3D 場景前繪製) =====

static void DrawSkyGradient(void) {
    // 深藍 -> 亮藍 -> 暖黃(地平線)
    Color stops[3] = {
        { 13, 71, 161, 255 },     // 深藍
        { 66, 165, 245, 255 },    // 亮藍
        { 255, 241, 118, 255 }    // 暖黃
    };
    int horizonY = SCREEN_HEIGHT / 2 + 60;
    for (int y = 0; y < horizonY; y++) {
        float f = (float)y / (float)horizonY;
        Color c;
        if (f < 0.55f) {
            float t = f / 0.55f;
            c.r = (unsigned char)(stops[0].r + (stops[1].r - stops[0].r) * t);
            c.g = (unsigned char)(stops[0].g + (stops[1].g - stops[0].g) * t);
            c.b = (unsigned char)(stops[0].b + (stops[1].b - stops[0].b) * t);
        } else {
            float t = (f - 0.55f) / 0.45f;
            c.r = (unsigned char)(stops[1].r + (stops[2].r - stops[1].r) * t);
            c.g = (unsigned char)(stops[1].g + (stops[2].g - stops[1].g) * t);
            c.b = (unsigned char)(stops[1].b + (stops[2].b - stops[1].b) * t);
        }
        c.a = 255;
        DrawRectangle(0, y, SCREEN_WIDTH, 1, c);
    }
    // 地平線以下(被 3D 地面覆蓋)
    DrawRectangle(0, horizonY, SCREEN_WIDTH, SCREEN_HEIGHT - horizonY,
                  CLITERAL(Color){ 124, 179, 66, 255 });
}

static void DrawSun(float t) {
    int sx = SCREEN_WIDTH - 140, sy = 110;
    float pulse = 1.0f + sinf(t * 1.5f) * 0.08f;

    // 外層光暈
    for (int r = 75; r > 30; r -= 5) {
        float a = (1.0f - (float)r / 75.0f) * 70.0f;
        DrawCircle(sx, sy, (int)(r * pulse),
                   CLITERAL(Color){ 255, 235, 59, (unsigned char)a });
    }
    // 太陽核心
    DrawCircle(sx, sy, (int)(35 * pulse), CLITERAL(Color){ 255, 245, 157, 255 });
    DrawCircle(sx, sy, (int)(26 * pulse), WHITE);

    // 旋轉光線
    for (int i = 0; i < 12; i++) {
        float angle = (i * 30.0f + t * 18.0f) * 3.14159f / 180.0f;
        float r1 = 40.0f, r2 = 58.0f + sinf(t * 2.5f + i) * 6.0f;
        int x1 = sx + (int)(cosf(angle) * r1);
        int y1 = sy + (int)(sinf(angle) * r1);
        int x2 = sx + (int)(cosf(angle) * r2);
        int y2 = sy + (int)(sinf(angle) * r2);
        DrawLine(x1, y1, x2, y2, CLITERAL(Color){ 255, 235, 59, 170 });
    }
}

static void DrawClouds(float t) {
    Color cloud = { 255, 255, 255, 235 };
    for (int i = 0; i < MENU_CLOUD_COUNT; i++) {
        float speed = 7.0f + (i % 3) * 5.0f;
        float baseX = (float)(i * 260) - t * speed;
        float x = fmodf(baseX, (float)(SCREEN_WIDTH + 260));
        if (x < -130.0f) x += (float)(SCREEN_WIDTH + 260);
        x -= 130.0f;
        float y = 50.0f + (i % 4) * 32.0f + sinf(t * 0.6f + i) * 6.0f;
        float s = 0.85f + (i % 3) * 0.35f;

        DrawCircle((int)x, (int)y, (int)(30 * s), cloud);
        DrawCircle((int)(x + 24 * s), (int)(y - 13 * s), (int)(24 * s), cloud);
        DrawCircle((int)(x + 48 * s), (int)(y - 2 * s), (int)(27 * s), cloud);
        DrawCircle((int)(x + 24 * s), (int)(y + 9 * s), (int)(22 * s), cloud);
    }
}

static void DrawBirds(float t) {
    Color bird = { 55, 71, 79, 230 };
    for (int i = 0; i < MENU_BIRD_COUNT; i++) {
        float speed = 28.0f + i * 14.0f;
        float x = fmodf(t * speed + i * 190.0f, (float)(SCREEN_WIDTH + 90)) - 45.0f;
        float y = 75.0f + i * 30.0f + sinf(t * 1.8f + i * 1.9f) * 14.0f;
        float wing = sinf(t * 8.0f + i * 2.5f) * 8.0f;

        DrawLine((int)(x - 13), (int)(y + wing), (int)x, (int)y, bird);
        DrawLine((int)x, (int)y, (int)(x + 13), (int)(y + wing), bird);
    }
}

// ===== 3D 場景元素 =====

// 漂浮金幣(旋轉+上下飄)
static void DrawMenuCoins(float t) {
    Color gold = { 255, 193, 7, 255 };
    Color goldLight = { 255, 235, 59, 255 };

    for (int i = 0; i < MENU_COIN_COUNT; i++) {
        float cx = g_menuCoins[i].x;
        float cy = g_menuCoins[i].y + sinf(t * 2.8f + i * 0.8f) * 0.3f;
        float cz = g_menuCoins[i].z;
        float spin = t * 4.5f + i * 1.4f;
        float w = fabsf(cosf(spin)) * 0.55f + 0.08f;

        // 金幣主體(旋轉薄片)
        DrawCube((Vector3){ cx, cy, cz }, w, 0.55f, 0.08f, gold);
        DrawCube((Vector3){ cx, cy, cz }, w * 0.65f, 0.38f, 0.1f, goldLight);

        // 光暈
        DrawCircle3D((Vector3){ cx, cy, cz }, 0.85f,
                     CLITERAL(Vector3){ 0.0f, 1.0f, 0.0f }, 90.0f,
                     CLITERAL(Color){ 255, 235, 59, 45 });
    }
}

// 花叢
static void DrawMenuFlowers(float t) {
    for (int i = 0; i < MENU_FLOWER_COUNT; i++) {
        float fx = g_menuFlowers[i].x;
        float fz = g_menuFlowers[i].z;
        Color c = g_menuFlowers[i].color;
        float sway = sinf(t * 1.5f + i * 0.9f) * 0.08f;

        // 莖
        DrawCube((Vector3){ fx, 0.2f, fz }, 0.06f, 0.4f, 0.06f,
                 CLITERAL(Color){ 76, 175, 80, 255 });
        // 花(小花球)
        DrawCube((Vector3){ fx + sway, 0.45f, fz }, 0.22f, 0.22f, 0.22f, c);
        DrawCube((Vector3){ fx + sway, 0.45f, fz }, 0.12f, 0.12f, 0.12f,
                 CLITERAL(Color){ 255, 255, 255, 200 });
    }
}

// 低多邊形火車車廂
static void DrawMenuTrainCar(float x, float z, Color body) {
    float w = 2.4f, h = 3.2f, len = 9.0f;
    Color dark = CLITERAL(Color){
        (unsigned char)(body.r * 0.65f),
        (unsigned char)(body.g * 0.65f),
        (unsigned char)(body.b * 0.65f), 255 };

    DrawCube((Vector3){ x, h * 0.5f, z }, w, h, len, body);            // 車身
    DrawCube((Vector3){ x, h + 0.12f, z }, w * 0.92f, 0.25f, len * 0.96f, dark); // 車頂
    DrawCube((Vector3){ x, 0.3f, z }, w * 0.85f, 0.6f, len * 0.92f,
             CLITERAL(Color){ 55, 55, 60, 255 });                      // 底盤

    // 車窗帶(朝向跑道的一側)
    float sideSign = (x < 0.0f) ? 1.0f : -1.0f;
    for (int i = -1; i <= 1; i++) {
        DrawCube((Vector3){ x + sideSign * (w * 0.5f + 0.03f), h * 0.62f, z + i * 2.7f },
                 0.08f, 0.85f, 1.7f, CLITERAL(Color){ 178, 223, 255, 255 });
    }
    // 車頭燈(靠近玩家的端面)
    DrawCube((Vector3){ x, h * 0.32f, z + len * 0.5f + 0.04f }, w * 0.72f, 0.32f, 0.1f,
             CLITERAL(Color){ 255, 245, 200, 255 });
}

// 貨櫃
static void DrawMenuContainer(float x, float z, Color body) {
    float w = 2.4f, h = 2.6f, len = 6.0f;
    Color rib = CLITERAL(Color){
        (unsigned char)(body.r * 0.72f),
        (unsigned char)(body.g * 0.72f),
        (unsigned char)(body.b * 0.72f), 255 };

    DrawCube((Vector3){ x, h * 0.5f, z }, w, h, len, body);
    float sideSign = (x < 0.0f) ? 1.0f : -1.0f;
    for (int i = -2; i <= 2; i++) { // 貨櫃波浪紋(細條模擬)
        DrawCube((Vector3){ x + sideSign * (w * 0.5f + 0.03f), h * 0.5f, z + i * 1.1f },
                 0.06f, h * 0.85f, 0.35f, rib);
    }
}

// 低多邊形樹
static void DrawMenuTreeObj(const MenuTree *t) {
    DrawCube((Vector3){ t->x, 0.9f, t->z }, 0.5f, 1.8f, 0.5f,
             CLITERAL(Color){ 121, 85, 72, 255 }); // 樹幹
    if (t->kind == 0) {
        DrawCube((Vector3){ t->x, 2.4f, t->z }, 2.2f, 1.6f, 2.2f, t->leaf);
        DrawCube((Vector3){ t->x, 3.6f, t->z }, 1.4f, 1.2f, 1.4f, t->leaf);
    } else if (t->kind == 2) {
        // 圓樹(球狀樹冠)
        DrawSphere((Vector3){ t->x, 2.8f, t->z }, 1.5f, t->leaf);
        DrawSphere((Vector3){ t->x - 0.7f, 2.3f, t->z + 0.4f }, 0.9f, t->leaf);
        DrawSphere((Vector3){ t->x + 0.7f, 2.4f, t->z - 0.3f }, 0.8f, t->leaf);
    } else {
        DrawCube((Vector3){ t->x, 2.2f, t->z }, 2.4f, 1.2f, 2.4f, t->leaf);
        DrawCube((Vector3){ t->x, 3.2f, t->z }, 1.7f, 1.0f, 1.7f, t->leaf);
        DrawCube((Vector3){ t->x, 4.1f, t->z }, 1.0f, 0.9f, 1.0f, t->leaf);
    }
}

// 背影奔跑角色(與遊戲角色同色系:黃帽T + 藍褲 + 紅鞋)
static void DrawMenuRunner(float t) {
    float px = 0.0f, pz = 2.0f;
    float swing = sinf(t * 9.0f) * 0.55f;

    // 陰影
    DrawCircle3D((Vector3){ px, 0.03f, pz }, 0.75f,
                 CLITERAL(Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f,
                 CLITERAL(Color){ 0, 0, 0, 60 });

    Color pants = CLITERAL(Color){ 48, 63, 159, 255 };
    Color shoes = CLITERAL(Color){ 244, 67, 54, 255 };
    Color hoodie = CLITERAL(Color){ 255, 193, 7, 255 };
    Color skin = CLITERAL(Color){ 255, 204, 188, 255 };

    // 腿(交替前後)
    DrawCube((Vector3){ px - 0.22f, 0.5f + swing * 0.12f, pz + swing * 0.35f },
             0.28f, 0.9f, 0.28f, pants);
    DrawCube((Vector3){ px + 0.22f, 0.5f - swing * 0.12f, pz - swing * 0.35f },
             0.28f, 0.9f, 0.28f, pants);
    DrawCube((Vector3){ px - 0.22f, 0.09f, pz + swing * 0.35f + 0.08f },
             0.3f, 0.18f, 0.5f, shoes);
    DrawCube((Vector3){ px + 0.22f, 0.09f, pz - swing * 0.35f + 0.08f },
             0.3f, 0.18f, 0.5f, shoes);

    // 軀幹 + 背包
    DrawCube((Vector3){ px, 1.4f, pz }, 0.75f, 0.95f, 0.45f, hoodie);
    DrawCube((Vector3){ px, 1.45f, pz + 0.32f }, 0.55f, 0.7f, 0.25f,
             CLITERAL(Color){ 121, 85, 72, 255 });

    // 手(與腿反相)
    DrawCube((Vector3){ px - 0.5f, 1.5f - swing * 0.18f, pz - swing * 0.28f },
             0.2f, 0.72f, 0.2f, hoodie);
    DrawCube((Vector3){ px + 0.5f, 1.5f + swing * 0.18f, pz + swing * 0.28f },
             0.2f, 0.72f, 0.2f, hoodie);
    DrawCube((Vector3){ px - 0.5f, 1.05f - swing * 0.18f, pz - swing * 0.28f },
             0.18f, 0.18f, 0.18f, skin);
    DrawCube((Vector3){ px + 0.5f, 1.05f + swing * 0.18f, pz + swing * 0.28f },
             0.18f, 0.18f, 0.18f, skin);

    // 頭(背影:頭髮 + 兜帽)
    DrawCube((Vector3){ px, 2.1f, pz }, 0.42f, 0.42f, 0.42f, skin);
    DrawCube((Vector3){ px, 2.18f, pz + 0.04f }, 0.46f, 0.34f, 0.46f,
             CLITERAL(Color){ 62, 39, 35, 255 });
    DrawCube((Vector3){ px, 1.9f, pz + 0.14f }, 0.5f, 0.24f, 0.3f, hoodie);

    // 頭頂提示箭頭(上下飄)
    float bob = sinf(t * 2.5f) * 0.12f;
    Color arrow = CLITERAL(Color){ 255, 235, 59, 235 };
    DrawCube((Vector3){ px, 2.95f + bob, pz }, 0.16f, 0.4f, 0.16f, arrow);
    DrawCube((Vector3){ px, 2.68f + bob, pz }, 0.34f, 0.16f, 0.34f, arrow);
}

// 封面 3D 場景主繪製
static void DrawMenuScene(float t) {
    MenuInitScene();

    // 遠山(更豔、有雪頂)
    DrawCube((Vector3){ -28.0f, 5.5f, -78.0f }, 24.0f, 11.0f, 6.0f,
             CLITERAL(Color){ 129, 199, 132, 255 });
    DrawCube((Vector3){ 0.0f, 7.0f, -82.0f }, 28.0f, 14.0f, 6.0f,
             CLITERAL(Color){ 102, 187, 106, 255 });
    DrawCube((Vector3){ 30.0f, 5.0f, -78.0f }, 22.0f, 10.0f, 6.0f,
             CLITERAL(Color){ 129, 199, 132, 255 });
    // 雪頂
    DrawCube((Vector3){ 0.0f, 13.0f, -82.0f }, 12.0f, 2.5f, 5.0f,
             CLITERAL(Color){ 236, 239, 241, 255 });
    DrawCube((Vector3){ -28.0f, 10.0f, -78.0f }, 8.0f, 1.8f, 4.0f,
             CLITERAL(Color){ 236, 239, 241, 255 });

    // 草地(更鮮綠)
    DrawPlane((Vector3){ 0.0f, 0.0f, -30.0f },
              CLITERAL(Vector2){ 190.0f, 190.0f },
              CLITERAL(Color){ 104, 159, 56, 255 });

    // 碎石道床
    DrawCube((Vector3){ 0.0f, 0.06f, -30.0f }, 9.2f, 0.12f, 140.0f,
             CLITERAL(Color){ 141, 110, 99, 255 });

    // 枕木(更多)
    for (int i = 0; i < 32; i++) {
        float z = 14.0f - i * 3.0f;
        DrawCube((Vector3){ 0.0f, 0.14f, z }, 8.4f, 0.12f, 0.7f,
                 CLITERAL(Color){ 93, 64, 55, 255 });
    }

    // 三條軌道的鐵軌(更亮)
    for (int lane = 0; lane < 3; lane++) {
        float lx = LANE_X_0 + lane * LANE_WIDTH;
        DrawCube((Vector3){ lx - 0.55f, 0.22f, -30.0f }, 0.12f, 0.1f, 140.0f,
                 CLITERAL(Color){ 207, 216, 220, 255 });
        DrawCube((Vector3){ lx + 0.55f, 0.22f, -30.0f }, 0.12f, 0.1f, 140.0f,
                 CLITERAL(Color){ 207, 216, 220, 255 });
    }

    // 兩側火車/貨櫃
    for (int i = 0; i < MENU_TRAIN_COUNT; i++) {
        if (g_menuTrains[i].kind == 0)
            DrawMenuTrainCar(g_menuTrains[i].x, g_menuTrains[i].z, g_menuTrains[i].body);
        else
            DrawMenuContainer(g_menuTrains[i].x, g_menuTrains[i].z, g_menuTrains[i].body);
    }

    // 樹木
    for (int i = 0; i < MENU_TREE_COUNT; i++)
        DrawMenuTreeObj(&g_menuTrees[i]);

    // 花叢
    DrawMenuFlowers(t);

    // 漂浮金幣
    DrawMenuCoins(t);

    // 背影奔跑角色
    DrawMenuRunner(t);
}

// ===== 封面 HUD 風格元素(暫停/分數/金幣/TOP RUN) =====
static void DrawMenuHud(float t) {
    // 頂部漸層(讓 HUD 好讀)
    for (int i = 0; i < 60; i++) {
        float a = (1.0f - i / 60.0f) * 0.4f;
        DrawRectangle(0, i, SCREEN_WIDTH, 1,
                      CLITERAL(Color){ 0, 0, 0, (unsigned char)(a * 255) });
    }

    // 暫停鍵(左上)
    DrawRectangleRounded(CLITERAL(Rectangle){ 20, 16, 48, 48 }, 0.25f, 8,
                         CLITERAL(Color){ 0, 0, 0, 110 });
    DrawRectangle(34, 28, 8, 24, WHITE);
    DrawRectangle(48, 28, 8, 24, WHITE);

    // 分數(中上)
    DrawTextCentered(22, "0", 40, WHITE);

    // 金幣(右上)
    DrawRectangleRounded(CLITERAL(Rectangle){ (float)(SCREEN_WIDTH - 190), 16, 170, 48 },
                         0.5f, 8, CLITERAL(Color){ 0, 0, 0, 110 });
    DrawCircle(SCREEN_WIDTH - 160, 40, 16, CLITERAL(Color){ 255, 193, 7, 255 });
    DrawCircle(SCREEN_WIDTH - 160, 40, 11, CLITERAL(Color){ 255, 235, 59, 255 });
    DrawText("$", SCREEN_WIDTH - 166, 27, 26, CLITERAL(Color){ 191, 144, 0, 255 });
    DrawText("0", SCREEN_WIDTH - 132, 26, 28, WHITE);

    // TOP RUN 頭像(右上,輕微脈動)
    float pulse = 1.0f + sinf(t * 3.0f) * 0.04f;
    int boxW = (int)(64 * pulse);
    int bx = SCREEN_WIDTH - 60 - boxW / 2;
    DrawRectangleRounded(CLITERAL(Rectangle){ (float)bx, 74, (float)boxW, (float)boxW },
                         0.2f, 8, CLITERAL(Color){ 255, 193, 7, 230 });
    DrawRectangleRoundedLines(CLITERAL(Rectangle){ (float)bx, 74, (float)boxW, (float)boxW },
                              0.2f, 8, WHITE);
    DrawText("TOP", bx + 12, 78, 16, CLITERAL(Color){ 120, 80, 0, 255 });
    DrawText("RUN", bx + 10, 96, 18, CLITERAL(Color){ 120, 80, 0, 255 });
}

// ===== 主選單(3D 場景封面 - 豔麗版) =====
void UIDrawMenu(int totalCoins, int highScore) {
    float t = GetTime();

    // --- 2D 天空背景(漸層 + 太陽 + 雲 + 鳥) ---
    DrawSkyGradient();
    DrawSun(t);
    DrawClouds(t);
    DrawBirds(t);

    // --- 3D 場景(動態相機:輕微搖曳) ---
    float camSway = sinf(t * 0.8f) * 0.15f;
    float camBob = sinf(t * 1.2f) * 0.08f;
    g_menuCam.position.x = camSway;
    g_menuCam.position.y = 3.8f + camBob;

    BeginMode3D(g_menuCam);
        DrawMenuScene(t);
    EndMode3D();

    // --- HUD 風格元素 ---
    DrawMenuHud(t);

    // --- 標題(更大、更豔) ---
    const char *title = "SUBWAY";
    const char *title2 = "RUNNER";
    int titleW = MeasureText(title, 80);
    int title2W = MeasureText(title2, 80);
    int tx = (SCREEN_WIDTH - titleW) / 2;
    int ty = 130;

    // 標題底板(半透明圓角)
    DrawRectangleRounded(CLITERAL(Rectangle){ (float)(tx - 50), (float)(ty - 20),
                          (float)(titleW + 100), 210.0f }, 0.12f, 14,
                         CLITERAL(Color){ 0, 0, 0, 100 });

    // 標題文字(黃/橘 + 粗描邊)
    DrawTextOutlined(tx, ty, title, 80, CLITERAL(Color){ 255, 235, 59, 255 });
    DrawTextOutlined((SCREEN_WIDTH - title2W) / 2, ty + 88, title2, 80,
                     CLITERAL(Color){ 255, 152, 0, 255 });

    // --- 統計(最高分/金幣) ---
    char buf[64];
    snprintf(buf, sizeof(buf), "BEST  %d", highScore);
    DrawTextCentered(370, buf, 26, WHITE);
    snprintf(buf, sizeof(buf), "COINS  %d", totalCoins);
    DrawTextCentered(402, buf, 26, CLITERAL(Color){ 255, 235, 59, 255 });

    // --- PLAY 按鈕(脈動 + 光暈) ---
    float pulse = 1.0f + sinf(t * 4.5f) * 0.06f;
    int btnW = (int)(280 * pulse);
    int btnH = (int)(76 * pulse);
    int bx = (SCREEN_WIDTH - btnW) / 2;
    int by = 460;
    Rectangle btn = { (float)bx, (float)by, (float)btnW, (float)btnH };

    // 按鈕光暈
    for (int r = 12; r > 0; r -= 3) {
        float a = (1.0f - (float)r / 12.0f) * 50.0f;
        DrawRectangleRounded(CLITERAL(Rectangle){ btn.x - r, btn.y - r,
                              btn.width + r * 2, btn.height + r * 2 },
                             0.5f, 16, CLITERAL(Color){ 76, 175, 80, (unsigned char)a });
    }

    DrawRectangleRounded(CLITERAL(Rectangle){ btn.x + 4, btn.y + 6, btn.width, btn.height },
                         0.5f, 16, CLITERAL(Color){ 0, 0, 0, 110 });
    DrawRectangleRounded(btn, 0.5f, 16, CLITERAL(Color){ 76, 175, 80, 255 });
    DrawRectangleRoundedLines(btn, 0.5f, 16, CLITERAL(Color){ 200, 255, 200, 220 });

    const char *play = "PLAY";
    int playW = MeasureText(play, 44);
    DrawTextOutlined((SCREEN_WIDTH - playW) / 2, by + (btnH - 44) / 2, play, 44, WHITE);

    // --- 底部提示 ---
    DrawTextCentered(575, "Press ENTER or SPACE to start", 22,
                     CLITERAL(Color){ 255, 255, 255, 230 });
    DrawTextSmart("← → 換跑道 | ↑ 跳躍 | ↓ 滑行 | P 暫停",
                  "ARROWS: Move | UP: Jump | DOWN: Slide | P: Pause",
                  (SCREEN_WIDTH - 480) / 2, 610, 19,
                  CLITERAL(Color){ 255, 255, 255, 190 });
}
// ===== HUD =====
void UIDrawHUD(const UIContext *ctx) {
    // 左上:分數
    DrawPanel(15, 15, 260, 70, COL_UI_BG);
    DrawTextSmart("分數", "SCORE", 30, 25, 18, COL_UI_ACCENT);
    DrawNumber(30, 48, 30, COL_UI_TEXT, "%d", (int)ctx->score);

    // 右上:金幣
    DrawPanel(SCREEN_WIDTH - 200, 15, 185, 70, COL_UI_BG);
    // 金幣圖示
    DrawCircle(SCREEN_WIDTH - 175, 50, 14, COL_COIN);
    DrawCircle(SCREEN_WIDTH - 175, 50, 8, CLITERAL(Color){ 255, 240, 150, 255 });
    DrawNumber(SCREEN_WIDTH - 150, 38, 30, COL_UI_TEXT, "%d", ctx->coins);

    // 左下:速度條
    DrawPanel(15, SCREEN_HEIGHT - 60, 220, 45, COL_UI_BG);
    DrawTextSmart("速度", "SPEED", 28, SCREEN_HEIGHT - 52, 16, COL_UI_ACCENT);
    float speedRatio = (ctx->speed - BASE_SPEED) / (MAX_SPEED - BASE_SPEED);
    if (speedRatio < 0) speedRatio = 0;
    if (speedRatio > 1) speedRatio = 1;
    DrawRectangle(90, SCREEN_HEIGHT - 45, 130 * speedRatio, 18, COL_UI_ACCENT);
    DrawRectangleLines(90, SCREEN_HEIGHT - 45, 130, 18, COL_UI_TEXT);

    // 道具效果指示
    int py = 100;
    if (ctx->hasMagnet) {
        DrawPanel(15, py, 180, 40, CLITERAL(Color){ 180, 50, 50, 220 });
        DrawTextSmart("磁鐵!", "MAGNET!", 30, py + 10, 20, COL_UI_TEXT);
        py += 48;
    }
    if (ctx->hasMultiplier) {
        DrawPanel(15, py, 180, 40, CLITERAL(Color){ 50, 160, 50, 220 });
        DrawTextSmart("2x 分數!", "2x SCORE!", 30, py + 10, 20, COL_UI_TEXT);
    }

    // 距離(右上小字)
    DrawNumber(SCREEN_WIDTH - 200, 95, 18, CLITERAL(Color){ 200, 200, 200, 255 },
               "%.0f m", ctx->distance);
}

// ===== 暫停 =====
void UIDrawPause(void) {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                  CLITERAL(Color){ 0, 0, 0, 150 });
    DrawTextSmart("暫停中", "PAUSED",
                  SCREEN_WIDTH / 2 - MeasureText("PAUSED", 50) / 2,
                  SCREEN_HEIGHT / 2 - 60, 50, COL_UI_TEXT);
    DrawTextSmart("按 P 繼續", "Press P to Resume",
                  SCREEN_WIDTH / 2 - MeasureText("Press P to Resume", 24) / 2,
                  SCREEN_HEIGHT / 2 + 20, 24, COL_UI_ACCENT);
}

// ===== GameOver =====
void UIDrawGameOver(const UIContext *ctx) {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                  CLITERAL(Color){ 0, 0, 0, 180 });

    int cx = SCREEN_WIDTH / 2;
    DrawTextSmart("遊戲結束", "GAME OVER",
                  cx - MeasureText("GAME OVER", 56) / 2,
                  180, 56, CLITERAL(Color){ 240, 80, 80, 255 });

    // 分數面板
    DrawPanel(cx - 200, 280, 400, 200, COL_UI_BG);
    DrawTextSmart("最終分數", "FINAL SCORE", cx - 100, 300, 22, COL_UI_ACCENT);
    DrawNumber(cx - 60, 330, 44, COL_UI_TEXT, "%d", (int)ctx->score);

    DrawTextSmart("金幣", "COINS", cx - 180, 400, 20, COL_UI_TEXT);
    DrawNumber(cx - 80, 400, 20, COL_COIN, "%d", ctx->coins);

    DrawTextSmart("最高分", "BEST", cx + 20, 400, 20, COL_UI_TEXT);
    DrawNumber(cx + 80, 400, 20, COL_UI_ACCENT, "%d", (int)ctx->highScore);

    // 重新開始提示
    if ((int)(GetTime() * 2) % 2 == 0) {
        DrawTextSmart("按 R 或 Enter 重新開始", "Press R or ENTER to Restart",
                      cx - MeasureText("Press R or ENTER to Restart", 24) / 2,
                      520, 24, COL_UI_TEXT);
        DrawTextSmart("按 Esc 回主選單", "Press ESC for Menu",
                      cx - MeasureText("Press ESC for Menu", 20) / 2,
                      560, 20, CLITERAL(Color){ 180, 180, 180, 255 });
    }
}

// 選單輸入
bool UIHandleMenuInput(void) {
    return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
}

// GameOver 輸入
bool UIHandleGameOverInput(void) {
    if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER)) return true;   // 重新開始
    if (IsKeyPressed(KEY_ESCAPE)) return false;                        // 回選單(由 game 判斷)
    return false;
}