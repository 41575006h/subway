// save.c - 存檔模組實作
// 使用簡單的文字格式存檔(每行一個數值),避免 JSON 解析複雜度
#ifndef SAVE_C
#define SAVE_C

#include "save.h"
#include <stdio.h>

static SaveData g_data = { 0, 0, 0 };
static bool g_loaded = false;

// 從檔案讀取(格式:三行數字 highScore totalCoins gamesPlayed)
static void LoadFromFile(void) {
    FILE *f = fopen(SAVE_FILE, "r");
    if (!f) {
        // 無存檔檔:使用預設值
        g_data.highScore = 0;
        g_data.totalCoins = 0;
        g_data.gamesPlayed = 0;
        printf("[Save] 無存檔檔,使用預設值\n");
        return;
    }

    int ok = fscanf(f, "%d %d %d",
                    &g_data.highScore, &g_data.totalCoins, &g_data.gamesPlayed);
    fclose(f);

    if (ok == 3) {
        printf("[Save] 讀取存檔成功: 最高分=%d, 金幣=%d, 場次=%d\n",
               g_data.highScore, g_data.totalCoins, g_data.gamesPlayed);
    } else {
        // 檔案格式錯誤:重設
        g_data.highScore = 0;
        g_data.totalCoins = 0;
        g_data.gamesPlayed = 0;
        printf("[Save] 存檔檔格式錯誤,已重設\n");
    }
}

void SaveInit(void) {
    if (g_loaded) return;
    g_loaded = true;
    LoadFromFile();
}

SaveData SaveGet(void) {
    return g_data;
}

// 寫入檔案
bool SaveWrite(const SaveData *data) {
    if (!data) return false;

    FILE *f = fopen(SAVE_FILE, "w");
    if (!f) {
        printf("[Save] 錯誤: 無法寫入 %s\n", SAVE_FILE);
        return false;
    }

    fprintf(f, "%d %d %d\n", data->highScore, data->totalCoins, data->gamesPlayed);
    fclose(f);
    return true;
}

// 更新最高分
bool SaveUpdateHighScore(int score) {
    if (score > g_data.highScore) {
        g_data.highScore = score;
        SaveWrite(&g_data);
        printf("[Save] 新最高分! %d\n", score);
        return true;
    }
    return false;
}

// 累加金幣
void SaveAddCoins(int coins) {
    g_data.totalCoins += coins;
    SaveWrite(&g_data);
}

#endif // SAVE_C