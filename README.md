# 地鐵跑酷 (Subway Runner)

3D 無盡跑酷遊戲，C 語言 + raylib 函式庫。四人團隊分工開發。

## 如何編譯與執行

### 方式一：一鍵編譯（推薦）
雙擊 `build.bat`，或在大約終端機執行：
```
build.bat
subway.exe
```

### 方式二：手動 gcc
```
gcc -Iinclude -Iraylib/include -Wall -Wextra -std=c11 -O2 -c src\*.c
gcc src\*.o -o subway.exe -Lraylib/lib -lraylib -lopengl32 -lgdi32 -lwinmm
```

### 執行需求
- `subway.exe` 旁邊必須有 `raylib.dll`（build.bat 會自動複製）

## 操作方式
| 按鍵 | 動作 |
|------|------|
| ← → 或 A D | 換跑道 |
| ↑ 或 空白鍵 | 跳躍 |
| ↓ 或 S | 滑行 |
| P 或 Esc | 暫停 |
| M | 靜音切換 |
| Enter / R | 開始 / 重新開始 |

## 專案結構
```
subway/
├── include/          # 標頭檔 (.h)
│   ├── config.h      # 共用常數/顏色/碰撞盒 (D)
│   ├── player.h      # 玩家 (A)
│   ├── world.h       # 世界環境 (B)
│   ├── obstacles.h   # 障礙物 (A)
│   ├── items.h       # 金幣道具 (B)
│   ├── collision.h   # 碰撞偵測 (A)
│   ├── ui.h          # 使用者介面 (C)
│   ├── audio.h       # 音效 (C)
│   └── save.h        # 存檔 (D)
├── src/              # 實作檔 (.c) — 與 include 同名
├── raylib/           # raylib 6.2 函式庫
│   ├── include/
│   └── lib/
├── assets/           # 音效/圖片資源(選填)
├── build.bat         # 一鍵編譯
└── Makefile          # (備用, 需 make)
```

## 四人分工
| 成員 | 負責模組 | 檔案 |
|------|----------|------|
| A (玩法) | 玩家控制、障礙物、碰撞 | player.c/h, obstacles.c/h, collision.c/h |
| B (世界) | 軌道環境、金幣道具 | world.c/h, items.c/h |
| C (UI) | 選單/HUD、音效 | ui.c/h, audio.c/h |
| D (系統) | 主程式、存檔、建置 | main.c, save.c/h, config.h, build.bat |

## 開發里程碑
- **M1 地基**: 專案骨架、編譯通過、玩家可移動 ✅
- **M2 玩法**: 障礙物生成、碰撞、金幣收集 ✅
- **M3 完整化**: UI、音效、存檔、道具 ✅
- **M4 整合測試**: 平衡調整、Bug 修正、效能優化

## 加入音效（選填）
將 `.wav` 檔放入 `assets/` 資料夾：
- `assets/jump.wav` — 跳躍
- `assets/coin.wav` — 吃金幣
- `assets/crash.wav` — 碰撞
- `assets/powerup.wav` — 道具

沒有音效檔遊戲仍可正常執行（靜音模式）。

## 存檔
最高分與累積金幣自動存到 `subway_save.json`（程式執行目錄）。