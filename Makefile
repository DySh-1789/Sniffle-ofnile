CXX_HOST := g++
CXX_WIN  := x86_64-w64-mingw32-g++

CXXFLAGS_COMMON := -std=c++17 -O2 -Wall -Wextra -Isrc
WIN_LDFLAGS     := -static -static-libgcc -static-libstdc++ -mwindows -lgdi32 -luser32 -lwinmm

CORE_SRCS := \
	src/assets/procedural_assets.cpp \
	src/audio/audio_synth.cpp \
	src/game/level.cpp \
	src/game/game.cpp \
	src/engine/renderer.cpp

WIN_TARGET  := build/NeonBreach.exe
TEST_TARGET := build/test_runner

.PHONY: all windows test clean

all: test windows

build:
	mkdir -p build

windows: build $(WIN_TARGET)

$(WIN_TARGET): $(CORE_SRCS) src/platform/platform_win32.cpp
	$(CXX_WIN) $(CXXFLAGS_COMMON) $(CORE_SRCS) src/platform/platform_win32.cpp -o $@ $(WIN_LDFLAGS)
	mkdir -p dist && cp $@ dist/NeonBreach.exe

test: build $(TEST_TARGET)
	./$(TEST_TARGET)

$(TEST_TARGET): $(CORE_SRCS) tests/test_runner.cpp
	$(CXX_HOST) $(CXXFLAGS_COMMON) $(CORE_SRCS) tests/test_runner.cpp -o $@

clean:
	rm -rf build
