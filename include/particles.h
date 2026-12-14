// particles.h - 粒子效果系統
// 負責：金幣收集特效、碰撞爆炸、跑步塵埃、速度線
#ifndef PARTICLES_H
#define PARTICLES_H

#include "config.h"

// 粒子類型
typedef enum {
    PARTICLE_COIN = 0,     // 金幣收集(金色閃光)
    PARTICLE_CRASH,        // 碰撞爆炸(紅色)
    PARTICLE_DUST,         // 跑步塵埃(灰色)
    PARTICLE_POWERUP,      // 道具效果(彩色)
    PARTICLE_LAND,         // 著地塵埃
    PARTICLE_COUNT
} ParticleType;

// 單一粒子
typedef struct Particle {
    float x, y, z;         // 位置
    float vx, vy, vz;      // 速度
    float life;            // 剩餘生命(秒)
    float maxLife;         // 初始生命
    float size;            // 大小
    Color color;           // 顏色
    bool active;           // 是否使用中
    ParticleType type;     // 類型
} Particle;

// 粒子管理器
#define MAX_PARTICLES 200

typedef struct ParticleSystem {
    Particle particles[MAX_PARTICLES];
} ParticleSystem;

// 初始化粒子系統
void ParticleInit(ParticleSystem *ps);

// 發射粒子(在指定位置發射 n 個)
void ParticleEmit(ParticleSystem *ps, ParticleType type,
                  float x, float y, float z, int count);

// 更新所有粒子
void ParticleUpdate(ParticleSystem *ps, float dt);

// 繪製所有粒子(在 3D 場景中)
void ParticleDraw(const ParticleSystem *ps);

// 重置(清除所有粒子)
void ParticleReset(ParticleSystem *ps);

// ===== 聖誕雪花系統(獨立於特效粒子池,持續飄落) =====
#define MAX_SNOWFLAKES 130

typedef struct Snowflake {
    float x, y, z;        // 位置
    float fallSpeed;      // 下落速度
    float swayPhase;      // 搖曳相位
    float swayAmp;        // 搖曳幅度
    float size;           // 大小
} Snowflake;

typedef struct SnowSystem {
    Snowflake flakes[MAX_SNOWFLAKES];
} SnowSystem;

// 初始化雪花(以玩家 z 為中心分佈)
void SnowInit(SnowSystem *ss, float playerZ);

// 更新:ss = 世界滾動速度(玩家速度),雪花隨世界向後飄 + 下落 + 搖曳
void SnowUpdate(SnowSystem *ss, float dt, float playerZ, float scrollSpeed);

// 繪製雪花(3D 場景中)
void SnowDraw(const SnowSystem *ss);

#endif // PARTICLES_H