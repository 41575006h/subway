# Makefile - 地鐵跑酷 (C + raylib)
# 使用: make 或 mingw32-make
# 編譯器: GCC (MinGW-w64 / MSYS2)

# ===== 工具鏈 =====
CC = gcc
CFLAGS = -Iinclude -Iraylib/include -Wall -Wextra -std=c11 -O2
LDFLAGS = -Lraylib/lib -lraylib -lopengl32 -lgdi32 -lwinmm
TARGET = subway.exe

# ===== 原始碼 =====
SRC = $(wildcard src/*.c)
OBJ = $(SRC:.c=.o)

# ===== 規則 =====
all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# 複製 raylib.dll 到執行目錄(若尚不存在)
$(TARGET): raylib/lib/raylib.dll
	if not exist raylib.dll copy raylib\lib\raylib.dll raylib.dll

clean:
	del /Q src\*.o $(TARGET) 2>nul || exit 0

run: $(TARGET)
	./$(TARGET)

.PHONY: all clean run