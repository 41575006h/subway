// particles.c - 粒子效果系統實作
#include "particles.h"
#include <stdlib.h>
#include <math.h>

// 初始化
void ParticleInit(ParticleSystem *ps) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        ps->particles[i].active = false;
    }
}

// 重置
void ParticleReset(ParticleSystem *ps) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        ps->particles[i].active = false;
    }
}

// 找可用粒子
static Particle *FindFree(ParticleSystem *ps) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!ps->particles[i].active) return &ps->particles[i];
    }
    return NULL;
}

// 設定粒子屬性(依類型)
static void SetupParticle(Particle *p, ParticleType type,
                          float x, float y, float z) {
    p->x = x; p->y = y; p->z = z;
    p->type = type;
    p->active = true;

    switch (type) {
        case PARTICLE_COIN:
            // 金色閃光:向上散開
            p->vx = ((float)GetRandomValue(-50, 50)) / 100.0f;
            p->vy = 2.0f + (float)GetRandomValue(0, 100) / 50.0f;
            p->vz = ((float)GetRandomValue(-50, 50)) / 100.0f;
            p->life = p->maxLife = 0.5f + (float)GetRandomValue(0, 30) / 100.0f;
            p->size = 0.1f + (float)GetRandomValue(0, 10) / 100.0f;
            p->color = CLITERAL(Color){ 255, 215, 0, 255 };
            break;

        case PARTICLE_CRASH:
            // 紅色爆炸:四散
            float angle = (float)GetRandomValue(0, 360) * 3.14159f / 180.0f;
            float speed = 3.0f + (float)GetRandomValue(0, 200) / 100.0f;
            p->vx = cosf(angle) * speed;
            p->vy = 1.0f + (float)GetRandomValue(0, 300) / 100.0f;
            p->vz = sinf(angle) * speed;
            p->life = p->maxLife = 0.8f + (float)GetRandomValue(0, 50) / 100.0f;
            p->size = 0.15f + (float)GetRandomValue(0, 20) / 100.0f;
            p->color = CLITERAL(Color){ 255, 80, 40, 255 };
            break;

        case PARTICLE_DUST:
            // 灰色塵埃:向後飄
            p->vx = ((float)GetRandomValue(-30, 30)) / 100.0f;
            p->vy = 0.5f + (float)GetRandomValue(0, 50) / 100.0f;
            p->vz = 1.0f + (float)GetRandomValue(0, 100) / 100.0f;  // 往後(+)
            p->life = p->maxLife = 0.3f + (float)GetRandomValue(0, 20) / 100.0f;
            p->size = 0.08f + (float)GetRandomValue(0, 8) / 100.0f;
            p->color = CLITERAL(Color){ 180, 170, 160, 150 };
            break;

        case PARTICLE_POWERUP:
            // 彩色:向上旋轉散開
            p->vx = ((float)GetRandomValue(-80, 80)) / 100.0f;
            p->vy = 3.0f + (float)GetRandomValue(0, 150) / 100.0f;
            p->vz = ((float)GetRandomValue(-80, 80)) / 100.0f;
            p->life = p->maxLife = 0.6f + (float)GetRandomValue(0, 40) / 100.0f;
            p->size = 0.12f + (float)GetRandomValue(0, 15) / 100.0f;
            // 隨機顏色
            int r = GetRandomValue(0, 2);
            if (r == 0) p->color = CLITERAL(Color){ 255, 100, 100, 255 };
            else if (r == 1) p->color = CLITERAL(Color){ 100, 255, 100, 255 };
            else p->color = CLITERAL(Color){ 100, 150, 255, 255 };
            break;

        case PARTICLE_LAND:
            // 著地塵埃:水平散開
            p->vx = ((float)GetRandomValue(-100, 100)) / 100.0f;
            p->vy = 0.3f + (float)GetRandomValue(0, 30) / 100.0f;
            p->vz = ((float)GetRandomValue(-100, 100)) / 100.0f;
            p->life = p->maxLife = 0.25f + (float)GetRandomValue(0, 15) / 100.0f;
            p->size = 0.1f + (float)GetRandomValue(0, 10) / 100.0f;
            p->color = CLITERAL(Color){ 200, 190, 180, 120 };
            break;

        default:
            p->life = p->maxLife = 0.5f;
            p->size = 0.1f;
            p->color = WHITE;
            break;
    }
}

// 發射粒子
void ParticleEmit(ParticleSystem *ps, ParticleType type,
                  float x, float y, float z, int count) {
    for (int i = 0; i < count; i++) {
        Particle *p = FindFree(ps);
        if (!p) return;  // 池滿
        SetupParticle(p, type, x, y, z);
    }
}

// 更新
void ParticleUpdate(ParticleSystem *ps, float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &ps->particles[i];
        if (!p->active) continue;

        // 生命遞減
        p->life -= dt;
        if (p->life <= 0) {
            p->active = false;
            continue;
        }

        // 移動
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->z += p->vz * dt;

        // 重力(除塵埃外)
        if (p->type != PARTICLE_DUST) {
            p->vy -= 8.0f * dt;
        }

        // 大小隨生命縮小
        float t = p->life / p->maxLife;
        p->size *= (0.95f + 0.05f * t);  // 緩慢縮小
    }
}

// 繪製
void ParticleDraw(const ParticleSystem *ps) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &ps->particles[i];
        if (!p->active) continue;

        // 淡出效果
        float alpha = (p->life / p->maxLife) * p->color.a;
        Color c = p->color;
        c.a = (unsigned char)alpha;

        // 用小球體模擬粒子
        DrawSphere((Vector3){ p->x, p->y, p->z }, p->size, c);
    }
}