CXX      := g++
CXXFLAGS := -std=c++17 -O3 -Wall -Wextra -MMD -MP -Iinclude
LDFLAGS  := -pthread

CORE_SRCS := \
	src/cvar.cpp \
	src/pak_loader.cpp \
	src/wad_loader.cpp \
	src/bsp_loader.cpp \
	src/mdl_loader.cpp \
	src/model_manager.cpp \
	src/map.cpp \
	src/weapons.cpp \
	src/player.cpp \
	src/entities.cpp \
	src/bot.cpp \
	src/game.cpp \
	src/renderer.cpp \
	src/jpeg_encoder.cpp \
	src/network.cpp \
	src/web_server.cpp \
	src/sdl_frontend.cpp

BUILD_DIR := build
CORE_OBJS := $(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(CORE_SRCS))
DEPS      := $(CORE_OBJS:.o=.d) $(BUILD_DIR)/main.d

-include $(DEPS)

.PHONY: all test run sdl2 clean

all: $(BUILD_DIR)/cs15_engine

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: src/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/main.o: src/main.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/cs15_engine: $(CORE_OBJS) $(BUILD_DIR)/main.o
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/cs15_tests: $(CORE_OBJS) tests/test_suite.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

test: $(BUILD_DIR)/cs15_tests
	./$(BUILD_DIR)/cs15_tests

run: $(BUILD_DIR)/cs15_engine
	./$(BUILD_DIR)/cs15_engine --web --port 8080

sdl2:
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -DCS15_USE_SDL2 $(CORE_SRCS) src/main.cpp -o $(BUILD_DIR)/cs15_engine_sdl $(LDFLAGS) $$(sdl2-config --cflags --libs)

clean:
	rm -rf $(BUILD_DIR)
