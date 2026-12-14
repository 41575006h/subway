// ui.h - 使用者介面模組
// 負責：主選單、HUD(分數/金幣/速度)、暫停畫面、GameOver 畫面
#ifndef UI_H
#define UI_H

#include "config.h"
#include "player.h"
#include "items.h"

// UI 模組需要知道的遊戲狀態
typedef struct UIContext {
    GameState state;
    float score;
    int coins;
    float speed;
    float distance;
    float highScore;
    int totalCoins;      // 累積金幣(存檔用)
    bool hasMagnet;
    bool hasMultiplier;
    float multiplierTimer;
    bool hasJetpack;
    float jetpackTimer;
    bool hasSneakers;
    float sneakerTimer;
    bool hasHoverboard;
    float hoverboardTimer;
    float chaseTimer;      // 保安追逐剩餘時間(>0 顯示警告)
} UIContext;

// 繪製主選單(顯示累積金幣與最高分)
void UIDrawMenu(int totalCoins, int highScore);

// 繪製遊戲中 HUD
void UIDrawHUD(const UIContext *ctx);

// 繪製暫停畫面
void UIDrawPause(void);

// 繪製 GameOver 畫面
// 回傳:玩家是否想重新開始(按 R 或 Enter)
void UIDrawGameOver(const UIContext *ctx);

// 檢查選單/GameOver 的輸入(回傳是否點擊開始)
bool UIHandleMenuInput(void);
bool UIHandleGameOverInput(void);

#endif // UI_H