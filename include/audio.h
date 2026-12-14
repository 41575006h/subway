// audio.h - 音效模組
// 負責：BGM 播放、音效播放(跳躍/金幣/碰撞/道具)
// 注意：若無音效檔,程式仍會正常執行(靜音模式)
#ifndef AUDIO_H
#define AUDIO_H

#include "config.h"

// 音效類型
typedef enum {
    SFX_JUMP = 0,
    SFX_COIN,
    SFX_CRASH,
    SFX_POWERUP,
    SFX_COUNT
} SfxType;

// 初始化音訊系統(載入音效檔,若無檔案則進入靜音模式)
void AudioInit(void);

// 釋放音訊資源
void AudioShutdown(void);

// 播放背景音樂(循環)
void AudioPlayBGM(void);

// 停止背景音樂
void AudioStopBGM(void);

// 每幀呼叫:維持 BGM 循環播放
void AudioUpdateBGM(void);

// 播放音效
void AudioPlaySFX(SfxType type);

// 切換靜音
void AudioToggleMute(void);

// 是否靜音中
bool AudioIsMuted(void);

#endif // AUDIO_H