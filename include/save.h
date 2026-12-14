// save.h - 存檔模組
// 負責：最高分與累積金幣的存檔/讀檔(寫入 JSON 檔)
#ifndef SAVE_H
#define SAVE_H

#include "config.h"

// 存檔資料
typedef struct SaveData {
    int highScore;      // 最高分
    int totalCoins;     // 累積金幣
    int gamesPlayed;    // 遊玩次數
} SaveData;

// 初始化存檔系統(從檔案讀取,若無檔案則建立預設值)
void SaveInit(void);

// 取得目前存檔資料(唯讀)
SaveData SaveGet(void);

// 儲存(把目前資料寫入檔案)
// 回傳:是否成功
bool SaveWrite(const SaveData *data);

// 更新最高分(若新分數較高則更新並存檔)
// 回傳:是否重新整理了最高分
bool SaveUpdateHighScore(int score);

// 累加金幣並存檔
void SaveAddCoins(int coins);

// 存檔檔名
#define SAVE_FILE "subway_save.json"

#endif // SAVE_H