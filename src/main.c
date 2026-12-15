// main.c - 地鐵跑酷 主程式
// 遊戲主迴圈與狀態機
//
// 四人分工:
//   成員A(玩法): player.c, obstacles.c, collision.c
//   成員B(世界): world.c, items.c
//   成員C(UI):   ui.c, audio.c
//   成員D(系統): save.c, main.c, Makefile
//
// 編譯: make (或 mingw32-make)
// 執行: subway.exe

#include "config.h"
#include "player.h"
#include "world.h"
#include "obstacles.h"
#include "items.h"
#include "collision.h"
#include "ui.h"
#include "audio.h"
#include "save.h"
#include "particles.h"

// Windows DPI 感知:讓視窗以螢幕原生像素繪製,避免被系統放大而模糊
// 注意:不引入完整 windows.h(會與 raylib 的 Rectangle/CloseWindow/DrawText 等符號衝突),
//       只最小宣告 DPI 所需的兩個 WinAPI 函式
#ifdef _WIN32
    __declspec(dllimport) void *__stdcall LoadLibraryA(const char *name);
    __declspec(dllimport) void *__stdcall GetProcAddress(void *module, const char *name);
#endif

// ===== 遊戲全域狀態 =====
static Player     g_player;
static World      g_world;
static Obstacles  g_obstacles;
static Items      g_items;
static ParticleSystem g_particles;
static GameState  g_state = STATE_MENU;
static float      g_highScore = 0;
static int        g_totalCoins = 0;
static bool       g_newHighScore = false;
static float      g_shakeTimer = 0.0f;   // 鏡頭震動(碰撞時)
static float      g_dustTimer = 0.0f;    // 跑步塵埃計時
static bool       g_prevGrounded = true; // 著地偵測(著地塵埃)
static float      g_chaseTimer = 0.0f;   // 保安追逐剩餘時間
static bool       g_chaseFromGraze = false; // 追逐是否由擦撞觸發(擦撞追逐中再擦撞=淘汰)
static float      g_grazeCooldown = 0.0f;   // 擦撞後無敵時間

// ===== 遊戲初始化 =====
static void GameInit(void) {
    PlayerInit(&g_player);
    WorldInit(&g_world);
    ObstaclesInit(&g_obstacles);
    ItemsInit(&g_items);
    ParticleInit(&g_particles);
    g_newHighScore = false;
    g_shakeTimer = 0.0f;
    g_dustTimer = 0.0f;
    g_prevGrounded = true;
    g_chaseTimer = GUARD_START_CHASE;   // 開局保安追逐
    g_chaseFromGraze = false;
    g_grazeCooldown = 0.0f;
}

// ===== 開始新遊戲 =====
static void StartGame(void) {
    GameInit();
    g_state = STATE_PLAYING;
}

// ===== 遊戲結束處理 =====
static void EndGame(void) {
    g_state = STATE_GAMEOVER;

    // 存檔:最高分 + 金幣
    SaveData data = SaveGet();
    data.gamesPlayed++;
    SaveWrite(&data);

    if ((int)g_player.score > g_highScore) {
        g_highScore = (int)g_player.score;
        SaveUpdateHighScore(g_highScore);
        g_newHighScore = true;
    }
    SaveAddCoins(g_player.coins);
    g_totalCoins = SaveGet().totalCoins;

    // 碰撞特效:紅色爆炸粒子 + 鏡頭震動
    ParticleEmit(&g_particles, PARTICLE_CRASH,
                 g_player.x, g_player.y + 1.0f, g_player.z, 30);
    g_shakeTimer = 0.4f;

    AudioPlaySFX(SFX_CRASH);
}

// ===== 更新(PLAYING 狀態) =====
static void UpdateGame(float dt) {
    // 玩家輸入與物理
    if (PlayerHandleInput(&g_player)) {
        // 動作音效(跳躍時)
        if (g_player.state == P_STATE_JUMP) {
            AudioPlaySFX(SFX_JUMP);
        }
    }
    // 腳下支撐高度(斜坡/車頂),物理與碰撞判定共用
    float supportY = CollisionGetSupportY(&g_player, &g_obstacles);
    PlayerUpdate(&g_player, dt, g_player.speed, supportY);

    // 世界滾動
    WorldUpdate(&g_world, g_player.z, g_player.x, supportY, g_player.y, dt);

    // 飄雪更新
    WorldUpdateSnow(dt);

    // 障礙物更新
    ObstaclesUpdate(&g_obstacles, g_player.z, dt, g_player.speed);

    // 金幣/道具更新(傳入障礙物,讓金幣配合障礙物生成)
    ItemsUpdate(&g_items, &g_obstacles, g_player.z, g_player.x, dt, g_player.speed);

    // 碰撞:障礙物(滑板可擋一次)
    if (CollisionCheckObstacles(&g_player, &g_obstacles, supportY)) {
        if (g_player.hoverboard) {
            // 滑板消耗:擋下撞擊,短時間無敵(鏡頭震動+特效)
            g_player.hoverboard = false;
            g_player.hoverboardTimer = 0.0f;
            g_grazeCooldown = 1.5f;   // 擋下後短暂无敵,避免立刻再撞
            g_shakeTimer = 0.35f;
            ParticleEmit(&g_particles, PARTICLE_POWERUP,
                         g_player.x, g_player.y + 0.5f, g_player.z, 20);
            AudioPlaySFX(SFX_POWERUP);
        } else {
            EndGame();
            return;
        }
    }

    // 擦撞偵測:移動中火車擦身而過 -> 保安追逐
    if (g_grazeCooldown > 0.0f) {
        g_grazeCooldown -= dt;
    } else if (g_chaseTimer > 0.0f && g_chaseFromGraze &&
               CollisionCheckGraze(&g_player, &g_obstacles)) {
        // 追擊中二次擦撞 -> 淘汰
        EndGame();
        return;
    } else if (g_grazeCooldown <= 0.0f &&
               CollisionCheckGraze(&g_player, &g_obstacles)) {
        // 第一次擦撞:觸發追逐(5~8 秒)
        g_chaseTimer = GUARD_GRAZE_CHASE;
        g_chaseFromGraze = true;
        g_grazeCooldown = GRAZE_COOLDOWN;
        ParticleEmit(&g_particles, PARTICLE_DUST,
                     g_player.x, g_player.y + 0.5f, g_player.z + 0.5f, 8);
    }

    // 碰撞:金幣/道具
    int coinsGained = 0;
    PowerUpType power = POWERUP_NONE;
    CollisionResult cr = CollisionCheckItems(&g_player, &g_items, &coinsGained, &power);
    if (cr == COLLIDE_COIN) {
        g_player.coins += coinsGained;
        if (power == POWERUP_MULTIPLIER) {
            g_player.multiplier = 2.0f;
            AudioPlaySFX(SFX_POWERUP);
            ParticleEmit(&g_particles, PARTICLE_POWERUP,
                         g_player.x, g_player.y + 1.0f, g_player.z, 15);
        } else if (power == POWERUP_MAGNET) {
            AudioPlaySFX(SFX_POWERUP);
            ParticleEmit(&g_particles, PARTICLE_POWERUP,
                         g_player.x, g_player.y + 1.0f, g_player.z, 15);
        } else if (power == POWERUP_JETPACK) {
            // 噴射背包:起飛(飛行中無敵,吃高空金幣)
            g_player.jetpack = true;
            g_player.jetpackTimer = JETPACK_DURATION;
            AudioPlaySFX(SFX_POWERUP);
            ParticleEmit(&g_particles, PARTICLE_POWERUP,
                         g_player.x, g_player.y + 1.0f, g_player.z, 20);
        } else if (power == POWERUP_SNEAKERS) {
            // 超級跑鞋:跳躍高度提升
            g_player.sneakers = true;
            g_player.sneakerTimer = SNEAKER_DURATION;
            AudioPlaySFX(SFX_POWERUP);
            ParticleEmit(&g_particles, PARTICLE_POWERUP,
                         g_player.x, g_player.y + 1.0f, g_player.z, 15);
        } else if (power == POWERUP_HOVERBOARD) {
            // 滑板:可擋一次撞擊
            g_player.hoverboard = true;
            g_player.hoverboardTimer = HOVERBOARD_DURATION;
            AudioPlaySFX(SFX_POWERUP);
            ParticleEmit(&g_particles, PARTICLE_POWERUP,
                         g_player.x, g_player.y + 1.0f, g_player.z, 15);
        }
        if (coinsGained > 0) {
            AudioPlaySFX(SFX_COIN);
            // 金幣收集特效(金色閃光)
            ParticleEmit(&g_particles, PARTICLE_COIN,
                         g_player.x, g_player.y + 1.0f, g_player.z,
                         4 + coinsGained * 2);
        }
    }

    // 倍率效果結束時還原
    if (!ItemsHasMultiplier(&g_items)) {
        g_player.multiplier = 1.0f;
    }

    // 噴射背包計時 + 火焰粒子
    if (g_player.jetpack) {
        g_player.jetpackTimer -= dt;
        if (g_player.jetpackTimer <= 0.0f) {
            g_player.jetpack = false;
            g_player.jetpackTimer = 0.0f;
        } else {
            // 火焰尾跡
            g_dustTimer -= dt;
            if (g_dustTimer <= 0.0f) {
                ParticleEmit(&g_particles, PARTICLE_POWERUP,
                             g_player.x, g_player.y + 0.3f, g_player.z + 0.6f, 2);
                g_dustTimer = 0.05f;
            }
        }
    }

    // 保安追逐計時
    if (g_chaseTimer > 0.0f) {
        g_chaseTimer -= dt;
        if (g_chaseTimer < 0.0f) g_chaseTimer = 0.0f;
    }

    // 速度隨時間增加
    if (g_player.speed < MAX_SPEED) {
        g_player.speed += SPEED_RAMP * dt;
        if (g_player.speed > MAX_SPEED) g_player.speed = MAX_SPEED;
    }

    // --- 粒子:著地塵埃(從空中落下時) ---
    if (g_prevGrounded == false && g_player.grounded) {
        ParticleEmit(&g_particles, PARTICLE_LAND,
                     g_player.x, 0.1f, g_player.z, 10);
    }
    g_prevGrounded = g_player.grounded;

    // --- 粒子:跑步塵埃(地面奔跑時持續) ---
    if (g_player.grounded && g_player.state != P_STATE_SLIDE) {
        g_dustTimer -= dt;
        if (g_dustTimer <= 0.0f) {
            ParticleEmit(&g_particles, PARTICLE_DUST,
                         g_player.x, 0.1f, g_player.z + 0.4f, 1);
            g_dustTimer = 0.12f;
        }
    }

    // 粒子更新
    ParticleUpdate(&g_particles, dt);
}

// ===== 繪製 =====
static void DrawGame(void) {
    // FOV 隨速度增加(速度感)
    float fov = 60.0f + (g_player.speed - BASE_SPEED) * 0.5f;
    if (fov > 75.0f) fov = 75.0f;
    g_world.camera.fovy = fov;

    // 鏡頭震動(碰撞後短時間)
    if (g_shakeTimer > 0.0f) {
        float s = g_shakeTimer * 0.6f;
        g_world.camera.position.x += (float)GetRandomValue(-100, 100) / 100.0f * s;
        g_world.camera.position.y += (float)GetRandomValue(-100, 100) / 100.0f * s * 0.5f;
    }

    // 3D 場景
    ClearBackground(COL_SKY);
    WorldDrawSky();   // 冬夜天空漸層 + 月亮 + 星星(2D)
    BeginMode3D(g_world.camera);
        WorldDraw(&g_world, g_player.z);
        ObstaclesDraw(&g_obstacles, g_player.z);
        ItemsDraw(&g_items, g_player.z);
        PlayerDraw(&g_player);
        // 保安 + 警犬追逐(跟在玩家後方,跟隨換跑道)
        if (g_chaseTimer > 0.0f) {
            WorldDrawChase(g_player.z, g_player.x, g_chaseTimer);
        }
        ParticleDraw(&g_particles);
    EndMode3D();

    // 飄雪(2D 螢幕空間,蓋在 3D 場景上)
    WorldDrawSnow();

    // 疊加特效:暗角 + 高速速度線
    float speedRatio = (g_player.speed - BASE_SPEED) / (MAX_SPEED - BASE_SPEED);
    if (speedRatio < 0.0f) speedRatio = 0.0f;
    if (speedRatio > 1.0f) speedRatio = 1.0f;
    WorldDrawOverlay(speedRatio);

    // 2D HUD
    UIContext ctx = {
        .state = g_state,
        .score = g_player.score,
        .coins = g_player.coins,
        .speed = g_player.speed,
        .distance = g_player.distance,
        .highScore = g_highScore,
        .totalCoins = g_totalCoins,
        .hasMagnet = ItemsHasMagnet(&g_items),
        .hasMultiplier = ItemsHasMultiplier(&g_items),
        .multiplierTimer = g_items.multiplierTimer,
        .hasJetpack = g_player.jetpack,
        .jetpackTimer = g_player.jetpackTimer,
        .hasSneakers = g_player.sneakers,
        .sneakerTimer = g_player.sneakerTimer,
        .hasHoverboard = g_player.hoverboard,
        .hoverboardTimer = g_player.hoverboardTimer,
        .chaseTimer = g_chaseTimer,
    };
    UIDrawHUD(&ctx);
}

// ===== 主迴圈 =====
int main(void) {
    // --- 系統初始化 ---
#ifdef _WIN32
    // 啟用 DPI 感知(必須在建立視窗前呼叫),視窗才能以原生像素清晰繪製
    {
        void *hShcore = LoadLibraryA("shcore.dll");
        if (hShcore) {
            // SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)
            typedef int (*PFN_SetDpiAwarenessContext)(void *context);
            PFN_SetDpiAwarenessContext pSet =
                (PFN_SetDpiAwarenessContext)GetProcAddress(hShcore, "SetProcessDpiAwarenessContext");
            if (pSet) pSet((void *)(intptr_t)-4); // PER_MONITOR_AWARE_V2
        }
    }
#endif
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Subway Runner - 地鐵跑酷");
    SetTargetFPS(TARGET_FPS);
    AudioInit();
    SaveInit();

    // 讀取存檔的最高分/金幣
    SaveData saved = SaveGet();
    g_highScore = saved.highScore;
    g_totalCoins = saved.totalCoins;

    // 預初始化(選單背景也需要)
    GameInit();

    // --- 主迴圈 ---
    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        switch (g_state) {
            case STATE_MENU:
                // 選單:按 Enter/Space 開始
                if (UIHandleMenuInput()) {
                    StartGame();
                }
                break;

            case STATE_PLAYING:
                // 暫停
                if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE)) {
                    g_state = STATE_PAUSED;
                    break;
                }
                // 靜音切換
                if (IsKeyPressed(KEY_M)) {
                    AudioToggleMute();
                }
                UpdateGame(dt);
                break;

            case STATE_PAUSED:
                // 繼續
                if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE)) {
                    g_state = STATE_PLAYING;
                }
                break;

            case STATE_GAMEOVER:
                // 重新開始 / 回選單
                if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER)) {
                    StartGame();
                }
                if (IsKeyPressed(KEY_ESCAPE)) {
                    g_state = STATE_MENU;
                }
                break;
        }

        // --- 繪製 ---
        BeginDrawing();

        switch (g_state) {
            case STATE_MENU:
                UIDrawMenu(g_totalCoins, (int)g_highScore);
                break;

            case STATE_PLAYING:
            case STATE_PAUSED:
                DrawGame();
                if (g_state == STATE_PAUSED) {
                    UIDrawPause();
                }
                break;

            case STATE_GAMEOVER: {
                DrawGame();
                // GameOver 面板(含新最高分提示)
                UIContext ctx = {
                    .state = g_state,
                    .score = g_player.score,
                    .coins = g_player.coins,
                    .speed = g_player.speed,
                    .distance = g_player.distance,
                    .highScore = g_highScore,
                    .totalCoins = g_totalCoins,
                    .hasMagnet = false,
                    .hasMultiplier = false,
                    .multiplierTimer = 0,
                    .hasJetpack = false,
                    .jetpackTimer = 0,
                    .hasSneakers = false,
                    .sneakerTimer = 0,
                    .hasHoverboard = false,
                    .hoverboardTimer = 0,
                    .chaseTimer = 0,
                };
                UIDrawGameOver(&ctx);
                if (g_newHighScore) {
                    DrawText("NEW HIGH SCORE!",
                             SCREEN_WIDTH / 2 - MeasureText("NEW HIGH SCORE!", 30) / 2,
                             250, 30, COL_UI_ACCENT);
                }
                break;
            }
        }

        EndDrawing();
    }

    // --- 清理 ---
    AudioShutdown();
    CloseWindow();
    return 0;
}