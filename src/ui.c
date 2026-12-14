// ui.c - 使用者介面實作
#include "ui.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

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
// zh: 中文文字, en: 英文文字
static void DrawTextSmart(const char *zh, const char *en,
                          int x, int y, int fontSize, Color color) {
    EnsureFont();
    if (g_useChinese) {
        // 用載入的字型,調整大小
        float scale = (float)fontSize / 32.0f;  // 假設字型基準 32
        DrawTextEx(g_font, zh, (Vector2){ (float)x, (float)y },
                   fontSize, 2, color);
        (void)scale;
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

// ===== 封面小工具 =====

// 畫圓角按鈕(帶陰影)
static void DrawMenuButton(int x, int y, int w, int h, const char *text,
                           Color bg, Color border, int fontSize) {
    // 陰影
    DrawRectangleRounded((Rectangle){ (float)x + 3, (float)y + 3, (float)w, (float)h },
                         0.3f, 8, CLITERAL(Color){ 0, 0, 0, 80 });
    // 主體
    DrawRectangleRounded((Rectangle){ (float)x, (float)y, (float)w, (float)h },
                         0.3f, 8, bg);
    // 邊框
    DrawRectangleRoundedLines((Rectangle){ (float)x, (float)y, (float)w, (float)h },
                              0.3f, 8, border);
    // 文字
    int tw = MeasureText(text, fontSize);
    DrawText(text, x + (w - tw) / 2, y + (h - fontSize) / 2, fontSize, COL_UI_TEXT);
}

// 畫金幣圖示
static void DrawMenuCoin(int x, int y, int radius) {
    DrawCircle(x, y, radius, CLITERAL(Color){ 255, 200, 50, 255 });
    DrawCircle(x, y, radius - 3, CLITERAL(Color){ 255, 230, 100, 255 });
    DrawCircle(x - radius/3, y - radius/3, radius/3, CLITERAL(Color){ 255, 255, 200, 200 });
}

// 畫城市建築
static void DrawMenuBuilding(int x, int y, int w, int h, Color color) {
    DrawRectangle(x, y, w, h, color);
    // 窗戶
    for (int wy = y + 10; wy < y + h - 15; wy += 20) {
        for (int wx = x + 8; wx < x + w - 12; wx += 18) {
            DrawRectangle(wx, wy, 10, 12, CLITERAL(Color){ 255, 255, 200, 180 });
        }
    }
}

// 畫橋樑
static void DrawMenuBridge(void) {
    int bridgeY = 400;
    int bridgeH = 60;
    
    // 橋面
    DrawRectangle(0, bridgeY, SCREEN_WIDTH, bridgeH, 
                  CLITERAL(Color){ 100, 100, 120, 255 });
    
    // 橋墩
    for (int i = 0; i < 5; i++) {
        int px = 100 + i * 250;
        DrawRectangle(px, bridgeY + bridgeH, 40, 100,
                      CLITERAL(Color){ 80, 80, 100, 255 });
    }
    
    // 護欄
    for (int i = 0; i < SCREEN_WIDTH; i += 30) {
        DrawRectangle(i, bridgeY - 15, 5, 15,
                      CLITERAL(Color){ 120, 120, 140, 255 });
    }
}

// 畫角色(簡化版)
static void DrawMenuCharacter(int x, int y, float scale, Color shirtColor) {
    // 身體
    DrawRectangle(x - 15*scale, y - 40*scale, 30*scale, 50*scale, shirtColor);
    // 頭
    DrawCircle(x, y - 55*scale, 18*scale, CLITERAL(Color){ 255, 220, 180, 255 });
    // 眼睛
    DrawCircle(x - 6*scale, y - 58*scale, 3*scale, CLITERAL(Color){ 50, 50, 50, 255 });
    DrawCircle(x + 6*scale, y - 58*scale, 3*scale, CLITERAL(Color){ 50, 50, 50, 255 });
    // 腿
    DrawRectangle(x - 12*scale, y + 10*scale, 10*scale, 25*scale,
                  CLITERAL(Color){ 60, 60, 80, 255 });
    DrawRectangle(x + 2*scale, y + 10*scale, 10*scale, 25*scale,
                  CLITERAL(Color){ 60, 60, 80, 255 });
}

// 畫軌道
static void DrawMenuTracks(void) {
    int trackY = 550;
    int trackH = 120;
    
    // 軌道背景
    DrawRectangle(0, trackY, SCREEN_WIDTH, trackH,
                  CLITERAL(Color){ 80, 70, 60, 255 });
    
    // 三條軌道
    for (int i = 0; i < 3; i++) {
        int tx = 200 + i * 300;
        // 軌道線
        DrawRectangle(tx - 40, trackY, 8, trackH,
                      CLITERAL(Color){ 180, 180, 200, 255 });
        DrawRectangle(tx + 32, trackY, 8, trackH,
                      CLITERAL(Color){ 180, 180, 200, 255 });
        // 枕木
        for (int j = 0; j < 6; j++) {
            int ty = trackY + 10 + j * 20;
            DrawRectangle(tx - 45, ty, 90, 8,
                          CLITERAL(Color){ 100, 80, 60, 255 });
        }
    }
}

// ===== 耶誕樹(2D,天際線裝飾) =====
static void DrawMenuXmasTree(int x, int y, float scale) {
    // 樹幹
    DrawRectangle((int)(x - 8 * scale), (int)(y - 20 * scale),
                  (int)(16 * scale), (int)(30 * scale),
                  CLITERAL(Color){ 110, 75, 45, 255 });
    // 三層樹冠(由下而上)
    Color green = COL_XMAS_GREEN;
    DrawTriangle((Vector2){ x - 50 * scale, y - 15 * scale },
                 (Vector2){ x + 50 * scale, y - 15 * scale },
                 (Vector2){ x, y - 70 * scale }, green);
    DrawTriangle((Vector2){ x - 40 * scale, y - 55 * scale },
                 (Vector2){ x + 40 * scale, y - 55 * scale },
                 (Vector2){ x, y - 105 * scale }, green);
    DrawTriangle((Vector2){ x - 30 * scale, y - 90 * scale },
                 (Vector2){ x + 30 * scale, y - 90 * scale },
                 (Vector2){ x, y - 135 * scale }, green);
    // 樹星(金色)
    DrawCircle((int)x, (int)(y - 140 * scale), (int)(8 * scale), COL_XMAS_GOLD);
    // 彩燈球
    Color bulbs[3] = { COL_XMAS_RED, COL_XMAS_GOLD,
                       CLITERAL(Color){ 90, 150, 255, 255 } };
    for (int b = 0; b < 6; b++) {
        float bx = x + ((b % 2 == 0) ? -1 : 1) * (12 + b * 6) * scale;
        float by = y - (25 + b * 18) * scale;
        DrawCircle((int)bx, (int)by, (int)(4 * scale), bulbs[b % 3]);
    }
    // 積雪(樹冠上緣)
    DrawRectangle((int)(x - 50 * scale), (int)(y - 18 * scale),
                  (int)(100 * scale), (int)(4 * scale), COL_SNOW);
}

// ===== 主選單(封面,耶誕夜主題) =====
void UIDrawMenu(int totalCoins, int highScore) {
    float time = GetTime();
    
    // === 背景:耶誕夜天空漸層(深藍 -> 紫) ===
    for (int i = 0; i < SCREEN_HEIGHT; i += 4) {
        float t = (float)i / SCREEN_HEIGHT;
        Color sky = CLITERAL(Color){
            (unsigned char)(18 + 40 * t),
            (unsigned char)(28 + 30 * t),
            (unsigned char)(62 + 60 * t),
            255
        };
        DrawRectangle(0, i, SCREEN_WIDTH, 4, sky);
    }
    
    // === 月亮 ===
    DrawCircle(100, 100, 45, CLITERAL(Color){ 245, 245, 220, 255 });
    DrawCircle(115, 92, 38, CLITERAL(Color){ 30, 40, 80, 255 });  // 月牙
    
    // === 星星(閃爍) ===
    for (int i = 0; i < 40; i++) {
        int sx = (i * 173 + 61) % SCREEN_WIDTH;
        int sy = (i * 97 + 23) % 300;
        float twinkle = 0.5f + 0.5f * sinf(time * 2.0f + i);
        Color star = CLITERAL(Color){ 255, 255, 220, (unsigned char)(120 + 100 * twinkle) };
        DrawCircle(sx, sy, 2, star);
    }
    
    // === 城市天際線 ===
    DrawMenuBuilding(50, 250, 80, 150, CLITERAL(Color){ 60, 75, 110, 255 });
    DrawMenuBuilding(150, 220, 100, 180, CLITERAL(Color){ 70, 85, 120, 255 });
    DrawMenuBuilding(270, 280, 70, 120, CLITERAL(Color){ 55, 70, 105, 255 });
    DrawMenuBuilding(900, 240, 90, 160, CLITERAL(Color){ 65, 80, 115, 255 });
    DrawMenuBuilding(1010, 260, 110, 140, CLITERAL(Color){ 75, 90, 125, 255 });
    DrawMenuBuilding(1140, 230, 80, 170, CLITERAL(Color){ 60, 75, 110, 255 });
    
    // === 耶誕樹(天際線兩側) ===
    DrawMenuXmasTree(420, 400, 1.0f);
    DrawMenuXmasTree(820, 405, 0.8f);
    
    // === 橋樑 ===
    DrawMenuBridge();
    
    // === 軌道 ===
    DrawMenuTracks();
    
    // === 角色 ===
    DrawMenuCharacter(350, 520, 1.2f, CLITERAL(Color){ 255, 100, 100, 255 });
    DrawMenuCharacter(650, 530, 1.0f, CLITERAL(Color){ 100, 200, 100, 255 });
    DrawMenuCharacter(950, 515, 1.1f, CLITERAL(Color){ 100, 150, 255, 255 });
    
    // === 飄雪(2D,時間驅動) ===
    for (int i = 0; i < 80; i++) {
        float speed = 40.0f + (i % 7) * 12.0f;
        float sx = fmodf((float)i * 137.0f + sinf(time * 0.8f + i) * 30.0f, (float)SCREEN_WIDTH);
        float sy = fmodf(time * speed + (float)i * 53.0f, (float)SCREEN_HEIGHT);
        float r = 1.5f + (i % 3);
        DrawCircle((int)sx, (int)sy, r, CLITERAL(Color){ 255, 255, 255, 200 });
    }
    
    // === 標題(3D 效果,耶誕紅金) ===
    const char *title = "SUBWAY RUNNER";
    int titleSize = 70;
    int titleX = SCREEN_WIDTH / 2 - MeasureText(title, titleSize) / 2;
    int titleY = 120;
    
    // 陰影
    DrawText(title, titleX + 4, titleY + 4, titleSize, 
             CLITERAL(Color){ 0, 0, 0, 100 });
    // 外框
    for (int i = -2; i <= 2; i++) {
        for (int j = -2; j <= 2; j++) {
            if (i != 0 || j != 0) {
                DrawText(title, titleX + i, titleY + j, titleSize,
                         CLITERAL(Color){ 90, 20, 25, 255 });
            }
        }
    }
    // 主體(耶誕紅)
    DrawText(title, titleX, titleY, titleSize, COL_XMAS_RED);
    
    // === 副標題 ===
    DrawTextSmart("3D 無盡跑酷遊戲", "3D Endless Runner",
                  SCREEN_WIDTH / 2 - MeasureText("3D Endless Runner", 24) / 2,
                  200, 24, COL_UI_TEXT);
    
    // === 耶誕祝賀標語(閃爍金色) ===
    const char *xmas = "MERRY CHRISTMAS!";
    int xmasColorA = (int)(180 + 75 * sinf(time * 3.0f));
    DrawText(xmas, SCREEN_WIDTH / 2 - MeasureText(xmas, 26) / 2, 235, 26,
             CLITERAL(Color){ 255, 205, 70, (unsigned char)xmasColorA });
    
    // === 金幣顯示 ===
    DrawMenuCoin(SCREEN_WIDTH - 150, 50, 20);
    DrawNumber(SCREEN_WIDTH - 120, 35, 28, COL_UI_TEXT, "%d", totalCoins);

    // === 最高分顯示 ===
    DrawTextSmart("最高分", "HIGH SCORE", SCREEN_WIDTH - 200, 90, 18, COL_UI_ACCENT);
    DrawNumber(SCREEN_WIDTH - 200, 112, 24, COL_UI_TEXT, "%d", highScore);
    
    // === 開始按鈕 ===
    float pulse = 1.0f + 0.05f * sinf(time * 3.0f);
    int btnW = (int)(300 * pulse);
    int btnH = (int)(80 * pulse);
    int btnX = SCREEN_WIDTH / 2 - btnW / 2;
    int btnY = 320;
    
    DrawMenuButton(btnX, btnY, btnW, btnH, "PLAY",
                   CLITERAL(Color){ 50, 180, 50, 255 },
                   CLITERAL(Color){ 255, 255, 255, 255 },
                   40);
    
    // === 操作說明 ===
    DrawPanel(SCREEN_WIDTH / 2 - 250, 620, 500, 80, 
              CLITERAL(Color){ 0, 0, 0, 150 });
    DrawTextSmart("← → 換跑道 | ↑ 跳躍 | ↓ 滑行 | P 暫停",
                  "ARROWS: Move | UP: Jump | DOWN: Slide | P: Pause",
                  SCREEN_WIDTH / 2 - 230, 645, 18, COL_UI_TEXT);
    
    // === 開始提示(閃爍) ===
    if ((int)(time * 2) % 2 == 0) {
        DrawTextSmart("按 Enter 或 空格 開始", "Press ENTER or SPACE to Start",
                      SCREEN_WIDTH / 2 - MeasureText("Press ENTER or SPACE to Start", 20) / 2,
                      700, 20, CLITERAL(Color){ 255, 255, 200, 255 });
    }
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