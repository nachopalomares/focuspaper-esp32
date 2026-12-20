CXX := clang++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -DPLATFORM_SIMULATOR -Isrc -Iplatform/native_sim
SDL_CFLAGS := $(shell sdl2-config --cflags)
SDL_LIBS := $(shell sdl2-config --libs)

CORE_SRCS := \
	src/core/storage.cpp \
	src/core/app_controller.cpp \
	src/ui/canvas_1bit.cpp \
	src/ui/ui_renderer.cpp \
	src/web/web_api.cpp

HDRS := $(wildcard src/*.h src/*/*.h platform/native_sim/*.h)

SIM_SRCS := \
	$(CORE_SRCS) \
	platform/native_sim/sim_http_server.cpp \
	platform/native_sim/sim_platform.cpp \
	src/main.cpp

TARGET := build/focuspaper_sim
TEST_TARGET := build/test_core
TEST_ASAN_TARGET := build/test_core_asan
ASAN_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -g

.PHONY: all run test test-asan clean

all: $(TARGET)

build:
	mkdir -p build

$(TARGET): $(SIM_SRCS) $(HDRS) | build
	$(CXX) $(CXXFLAGS) $(SDL_CFLAGS) $(SIM_SRCS) -o $(TARGET) $(SDL_LIBS)

run: $(TARGET)
	./$(TARGET) data

$(TEST_TARGET): $(CORE_SRCS) $(HDRS) tests/test_core.cpp | build
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) tests/test_core.cpp -o $(TEST_TARGET)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

$(TEST_ASAN_TARGET): $(CORE_SRCS) $(HDRS) tests/test_core.cpp | build
	$(CXX) $(CXXFLAGS) $(ASAN_FLAGS) $(CORE_SRCS) tests/test_core.cpp -o $(TEST_ASAN_TARGET)

test-asan: $(TEST_ASAN_TARGET)
	./$(TEST_ASAN_TARGET)

clean:
	rm -rf build
