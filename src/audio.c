// audio.c - 音效模組實作(程序化合成)
// 不需要外部音效檔:執行期合成 16-bit 單聲道 WAV,再用 LoadSoundFromWave 載入
// 音效內容:
//   SFX_JUMP    : 上升 chirp(250->650Hz)
//   SFX_COIN    : 兩音符合成器風鈴(988Hz -> 1319Hz)
//   SFX_CRASH   : 噪音爆炸 + 低頻撞擊
//   SFX_POWERUP : 上行琶音(523/659/784/1047Hz)
#include "audio.h"
#include <stdio.h>
#include <math.h>

#define SAMPLE_RATE 44100
#define TWO_PI 6.28318530718f

static Sound g_sfx[SFX_COUNT];
static bool  g_muted = false;
static bool  g_inited = false;

// BGM 前置宣告(實作於檔案下方)
static Sound g_bgm = { 0 };
static bool  g_bgmLoaded = false;
static bool  g_bgmWanted = false;

// 各音效長度(秒)
static float SfxDuration(int type) {
    switch (type) {
        case SFX_JUMP:    return 0.20f;
        case SFX_COIN:    return 0.18f;
        case SFX_CRASH:   return 0.55f;
        case SFX_POWERUP: return 0.42f;
        default:          return 0.20f;
    }
}

// 合成一個音效的 Wave(16-bit mono)
static Wave SynthWave(int type) {
    float dur = SfxDuration(type);
    int n = (int)(SAMPLE_RATE * dur);

    Wave w = { 0 };
    w.frameCount  = n;
    w.sampleRate  = SAMPLE_RATE;
    w.sampleSize  = 16;
    w.channels    = 1;
    w.data        = MemAlloc((unsigned int)(n * 2));

    short *samples = (short *)w.data;
    if (!samples) { w.frameCount = 0; return w; }

    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float v = 0.0f;

        switch (type) {
            case SFX_JUMP: {
                // 上升 chirp + 快速衰減
                float f = 250.0f + (650.0f - 250.0f) * (t / dur);
                v = sinf(TWO_PI * f * t) * expf(-t * 10.0f) * 0.50f;
                break;
            }
            case SFX_COIN: {
                // 兩音符合成器(方波感):B5 -> E6
                float f, env;
                if (t < 0.06f) { f = 988.0f;  env = expf(-t * 25.0f); }
                else           { f = 1319.0f; env = expf(-(t - 0.06f) * 16.0f); }
                v = (sinf(TWO_PI * f * t) >= 0.0f ? 1.0f : -1.0f) * env * 0.30f;
                break;
            }
            case SFX_CRASH: {
                // 白噪音(用 raylib 亂數)+ 55Hz 低頻撞擊,指數衰減
                float noise = (float)GetRandomValue(0, 65535) / 32767.5f - 1.0f;
                v = (noise * 0.75f + sinf(TWO_PI * 55.0f * t) * 0.55f)
                    * expf(-t * 7.0f) * 0.60f;
                break;
            }
            case SFX_POWERUP: {
                // 上行琶音 C5-E5-G5-C6,每音 0.09 秒
                int step = (int)(t / 0.09f);
                if (step > 3) step = 3;
                static const float notes[4] = { 523.25f, 659.25f, 784.0f, 1046.5f };
                float env = expf(-(t - step * 0.09f) * 9.0f);
                v = sinf(TWO_PI * notes[step] * t) * env * 0.40f;
                break;
            }
            default: break;
        }

        // 限幅
        if (v >  1.0f) v =  1.0f;
        if (v < -1.0f) v = -1.0f;
        samples[i] = (short)(v * 32767.0f);
    }
    return w;
}

// 初始化:合成並載入所有音效
void AudioInit(void) {
    if (g_inited) return;
    g_inited = true;

    InitAudioDevice();

    for (int i = 0; i < SFX_COUNT; i++) {
        Wave w = SynthWave(i);
        if (w.frameCount > 0) {
            g_sfx[i] = LoadSoundFromWave(w);
            UnloadWave(w);
        } else {
            g_sfx[i] = (Sound){ 0 };
        }
    }
    printf("[Audio] 程序化音效合成完成(4 種)\n");
}

void AudioShutdown(void) {
    if (!g_inited) return;
    // 釋放所有音效(零初始化的 Sound 呼叫 UnloadSound 是安全的 no-op)
    for (int i = 0; i < SFX_COUNT; i++) UnloadSound(g_sfx[i]);
    if (g_bgmLoaded) { StopSound(g_bgm); UnloadSound(g_bgm); g_bgmLoaded = false; }
    CloseAudioDevice();
    g_inited = false;
}

// ===== BGM:程序化合成「Jingle Bells」風格聖誕旋律 =====
// 鈴聲音色(正弦+泛音、指數衰減)+ 低音伴奏,循環播放
#define BGM_BEAT 0.30f   // 每拍秒數(≈200 BPM)

// 旋律音符表:{頻率, 拍數}(C 大調)
// Jingle Bells 副歌:E E E | E E E | E G C. D. E | F F F F. F. E E E. D. D E. D. G
typedef struct { float freq; float beats; } BgmNote;
static const BgmNote g_melody[] = {
    { 329.63f, 1 }, { 329.63f, 1 }, { 329.63f, 2 },          // Jingle bells, jingle bells
    { 329.63f, 1 }, { 329.63f, 1 }, { 329.63f, 2 },          // jingle all the way
    { 329.63f, 1 }, { 392.00f, 1 }, { 261.63f, 1.5f },       // Oh what fun it is to
    { 293.66f, 0.5f }, { 329.63f, 4 },                       // ride in a one-horse open sleigh
    { 349.23f, 1 }, { 349.23f, 1 }, { 349.23f, 1.5f },       // Hey!
    { 349.23f, 0.5f },                                       // (F F F F.)
    { 349.23f, 1 }, { 329.63f, 1 }, { 329.63f, 1 },          // jingle bells, jingle bells
    { 329.63f, 0.5f }, { 329.63f, 0.5f },                    // (E E.)
    { 329.63f, 1 }, { 293.66f, 1 }, { 293.66f, 1 },          // jingle all the way
    { 293.66f, 1 }, { 329.63f, 1 },                          // Oh what fun it is to ride
    { 392.00f, 2 }, { 392.00f, 2 },                          // in a one-horse open sleigh!
};
#define MELODY_NOTES (sizeof(g_melody) / sizeof(g_melody[0]))

// 低音伴奏:每 2 拍一個根音(C3/G2 交替)
static const float g_bass[] = { 130.81f, 98.00f, 130.81f, 98.00f };

// 合成 BGM 的 Wave(16-bit mono)
static Wave SynthBGMWave(void) {
    // 總拍數
    float totalBeats = 0;
    for (int i = 0; i < (int)MELODY_NOTES; i++) totalBeats += g_melody[i].beats;
    float dur = totalBeats * BGM_BEAT + 0.4f;   // 尾端留衰減時間
    int n = (int)(SAMPLE_RATE * dur);

    Wave w = { 0 };
    w.frameCount  = n;
    w.sampleRate  = SAMPLE_RATE;
    w.sampleSize  = 16;
    w.channels    = 1;
    w.data        = MemAlloc((unsigned int)(n * 2));

    short *samples = (short *)w.data;
    if (!samples) { w.frameCount = 0; return w; }

    // 預先計算每個音符的起始取樣位置
    float noteStart[64];
    int noteCount = (int)MELODY_NOTES;
    float acc = 0;
    for (int i = 0; i < noteCount; i++) {
        noteStart[i] = acc;
        acc += g_melody[i].beats * BGM_BEAT;
    }

    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float v = 0.0f;

        // --- 旋律:鈴聲音色(基頻 + 2 倍泛音 + 3 倍泛音),音符內指數衰減 ---
        for (int k = 0; k < noteCount; k++) {
            float t0 = noteStart[k];
            float t1 = t0 + g_melody[k].beats * BGM_BEAT;
            if (t >= t0 && t < t1) {
                float nt = t - t0;                       // 音符內時間
                float f  = g_melody[k].freq;
                float env = expf(-nt * 3.0f);            // 鈴聲衰減
                // 起音(避免爆音)
                if (nt < 0.01f) env *= nt / 0.01f;
                float tone = sinf(TWO_PI * f * nt)
                           + 0.45f * sinf(TWO_PI * f * 2.0f * nt)
                           + 0.20f * sinf(TWO_PI * f * 3.0f * nt);
                v += tone * env * 0.30f;
                break;
            }
        }

        // --- 低音:每 2 拍一個根音,柔和正弦 ---
        int bassIdx = (int)(t / (BGM_BEAT * 2.0f)) % 4;
        float bt = fmodf(t, BGM_BEAT * 2.0f);
        float benv = expf(-bt * 1.5f);
        if (bt < 0.02f) benv *= bt / 0.02f;
        v += sinf(TWO_PI * g_bass[bassIdx] * t) * benv * 0.18f;

        // 限幅
        if (v >  1.0f) v =  1.0f;
        if (v < -1.0f) v = -1.0f;
        samples[i] = (short)(v * 32767.0f);
    }
    return w;
}

void AudioPlayBGM(void) {
    if (!g_inited) return;
    g_bgmWanted = true;
    if (!g_bgmLoaded) {
        Wave w = SynthBGMWave();
        if (w.frameCount > 0) {
            g_bgm = LoadSoundFromWave(w);
            UnloadWave(w);
            g_bgmLoaded = true;
            printf("[Audio] 聖誕 BGM 合成完成(Jingle Bells)\n");
        }
    }
    if (g_bgmLoaded) PlaySound(g_bgm);
}

void AudioStopBGM(void) {
    g_bgmWanted = false;
    if (g_bgmLoaded) StopSound(g_bgm);
}

// 每幀呼叫:循環播放(曲終自動重播)
void AudioUpdateBGM(void) {
    if (!g_bgmWanted || !g_bgmLoaded) return;
    if (!IsSoundPlaying(g_bgm)) PlaySound(g_bgm);
}

// 播放音效
void AudioPlaySFX(SfxType type) {
    if (g_muted || !g_inited) return;
    if (type < 0 || type >= SFX_COUNT) return;
    PlaySound(g_sfx[type]);
}

void AudioToggleMute(void) {
    g_muted = !g_muted;
    SetMasterVolume(g_muted ? 0.0f : 1.0f);
}

bool AudioIsMuted(void) {
    return g_muted;
}