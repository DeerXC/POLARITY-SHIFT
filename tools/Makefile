# The tests of POLARITY SHIFT. They run the REAL game logic (enemies, waves, boss, modules, combat: ../src) without a window: the renderer, the audio and the keyboard are
# stand-ins (balance_sim/stubs.cpp, balance_sim/native/Windows.h), so they build and run on any machine with a C++20 compiler (g++ / clang++), Windows or not.
#
#   make -C tools test          build and run every test
#   make -C tools test -j4      ... in parallel
#   make -C tools sim           the balance simulator (measure with balance_sim/balance.py, which builds its own fast copy)
#   make -C tools audio-test    the audio: its arithmetic, and the real engine on a mock of XAudio2
#   make -C tools clean
#
# The sound effects and the music are Python (tools/audio): `python tools/audio/build_sfx.py --check` and `python tools/audio/build_bgm.py --check`.

CXX      ?= g++
CXXFLAGS ?= -std=c++20 -O1 -Wall -Wextra -Wno-unused-parameter
ROOT     := ..
SRC      := $(ROOT)/src
SIM      := balance_sim
BUILD    := build
INCLUDES := -I $(SIM)/native -I $(SRC) -I $(SIM)
# POLARITY_HEADLESS: the code that would call the real Windows API takes its portable path, so a Windows compiler (MinGW) builds the tests like g++ on Linux
INCLUDES += -DPOLARITY_HEADLESS
# every object also writes the headers it read (.d next to the .o), so a change in a header (Balance.h ...) rebuilds what uses it.
# (DEPFLAGS is apart from CXXFLAGS, which CI sets on the command line)
# The .d names its object as $(BUILD)/...: a folder that was built under two spellings (build/fast, E:/.../build/fast) still finds its headers.
DEPFLAGS = -MMD -MP -MT '$$(BUILD)/$(patsubst $(BUILD)/%,%,$@)'

# the game logic that every simulation test links (the drawing of the boss and of the enemies is in it: its stand-ins draw nothing)
LOGIC := boss/GameBoss.cpp boss/BossGeometry.cpp boss/BossBullets.cpp boss/BossDrones.cpp boss/BossScheduler.cpp boss/BossAttacks.cpp \
         boss/BossPhases.cpp boss/BossSim.cpp boss/BossDraw.cpp boss/BossWreck.cpp boss/BossWreckDraw.cpp boss/BossMask.cpp \
         core/Collision.cpp core/DebugOptions.cpp core/Loc.cpp \
         game/BeamFx.cpp game/Combat.cpp game/Impact.cpp game/Tide.cpp game/TideGate.cpp game/Wrecks.cpp game/WreckBelt.cpp game/Cruiser.cpp game/CruiserDraw.cpp game/Dock.cpp game/DockDraw.cpp game/Rift.cpp game/RiftDraw.cpp game/FieldSigns.cpp game/TimeFlow.cpp game/EnemyArt.cpp \
         game/EnemyBullets.cpp game/EnemyDraw.cpp game/EnemyMoves.cpp game/EnemyRival.cpp game/GameEffect.cpp game/GameEnemy.cpp game/GamePlayer.cpp game/GamePlayerBullet.cpp \
         game/GameSpecialShot.cpp game/GameState.cpp game/GameVfx.cpp game/GameWave.cpp game/RunStep.cpp game/ScreenShake.cpp \
         rogue/Meta.cpp rogue/Modules.cpp rogue/ModulesData.cpp rogue/ModulesDirector.cpp rogue/ModulesEffects.cpp rogue/ModulesPick.cpp rogue/ModulesStats.cpp
LOGIC_OBJ := $(addprefix $(BUILD)/obj/,$(LOGIC:.cpp=.o)) $(BUILD)/obj/stubs.o

SIM_TESTS := mine_test abandon_test boss_break_test boss_hit_test boss_p2_test boss_score_test module_fx_test pick_test step_b_test boon_test perfect_test run_report_test
# display_test needs no game logic at all (src/core/DisplayMath.h is plain C++); save_test links the real GameSave
TESTS     := $(SIM_TESTS) save_test display_test rank_test

.PHONY: all test sim sim-selftest audio-test audio-scenario clean
all: test

test: $(addprefix run-,$(TESTS)) sim-selftest audio-test

# ---- objects
$(BUILD)/obj/%.o: $(SRC)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/obj/stubs.o: $(SIM)/stubs.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/obj/test_%.o: $(SIM)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) $(INCLUDES) -c $< -o $@

# ---- the simulation tests: the logic, the stand-ins and the test itself
$(addprefix $(BUILD)/,$(SIM_TESTS)): $(BUILD)/%: $(BUILD)/obj/test_%.o $(LOGIC_OBJ)
	$(CXX) $^ $(LDFLAGS) -o $@

$(BUILD)/sim: $(BUILD)/obj/test_sim_main.o $(LOGIC_OBJ)
	$(CXX) $^ $(LDFLAGS) -o $@

# ---- the save file: the real GameSave against files in a scratch folder
$(BUILD)/save_test: $(BUILD)/obj/test_save_test.o $(BUILD)/obj/game/GameSave.o
	$(CXX) $^ $(LDFLAGS) -o $@

# ---- the arithmetic of the display (how a 16:9 game fits a screen of any shape, the scale-down of a supersample): a header and nothing else
$(BUILD)/display_test: $(BUILD)/obj/test_display_test.o
	$(CXX) $^ $(LDFLAGS) -o $@

# ---- the rank of a cleared run: headers and nothing else
$(BUILD)/rank_test: $(BUILD)/obj/test_rank_test.o
	$(CXX) $^ $(LDFLAGS) -o $@

# every test runs in a scratch folder of its own (they write save files and logs)
run-%: $(BUILD)/%
	@mkdir -p $(BUILD)/run/$*
	@echo "== $*"
	@cd $(BUILD)/run/$* && $(CURDIR)/$(BUILD)/$*  > output.txt 2>&1; code=$$?; tail -n 3 output.txt; exit $$code

sim: $(BUILD)/sim

sim-selftest: $(BUILD)/sim
	@mkdir -p $(BUILD)/run/sim
	@cd $(BUILD)/run/sim && $(CURDIR)/$(BUILD)/sim --selftest

# ---- the audio: its arithmetic (headers and nothing else), and the real engine on a mock of XAudio2 that mixes. The groups of the engine test run side by side.
ENGINE_TESTS := routing ducking heartbeat layers faces stinger settings loud
audio-test: $(addprefix run-audio-,logic heat) $(addprefix run-engine-,$(ENGINE_TESTS))

$(BUILD)/test_audio_logic: audio/test_audio_logic.cpp $(SRC)/core/AudioLogic.h
	@mkdir -p $(BUILD)
	$(CXX) -std=c++20 -O1 -Wall -Wextra -I $(SRC) $< -o $@
$(BUILD)/test_heat_floor: audio/test_heat_floor.cpp $(SRC)/core/AudioHeat.h $(SRC)/core/AudioLogic.h
	@mkdir -p $(BUILD)
	$(CXX) -std=c++20 -O1 -Wall -Wextra -I $(SRC) $< -o $@
run-audio-logic: $(BUILD)/test_audio_logic
	@$<
run-audio-heat: $(BUILD)/test_heat_floor
	@$<

ENGINE_FLAGS := -std=c++20 -O2 -Wall -Wno-unknown-pragmas -I audio/engine_test/mock -I $(SRC)
ENGINE_OBJ   := $(addprefix $(BUILD)/engine/,GameAudio.o AudioFiles.o AudioLimiter.o OggDecode.o GameSettings.o mock_xaudio2.o ogg_cache.o stb_vorbis.o)
$(BUILD)/engine/OggDecode.o: ENGINE_FLAGS += -DDecode=DecodeFile

$(BUILD)/engine/%.o: $(SRC)/core/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(ENGINE_FLAGS) -MMD -MP -c $< -o $@
$(BUILD)/engine/%.o: audio/engine_test/mock/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(ENGINE_FLAGS) -MMD -MP -c $< -o $@
$(BUILD)/engine/%.o: audio/engine_test/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(ENGINE_FLAGS) -MMD -MP -c $< -o $@
$(BUILD)/engine/stb_vorbis.o: $(SRC)/third_party/stb_vorbis.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -w -c $< -o $@
$(BUILD)/engine/test_engine $(BUILD)/engine/scenario: %: %.o $(ENGINE_OBJ)
	$(CXX) $^ $(LDFLAGS) -o $@

# (it reads the sound files of the game: it runs in the folder of the project)
run-engine-%: $(BUILD)/engine/test_engine
	@cd .. && $(CURDIR)/$< $*

# the gains of the buses over 14 seconds of a boss fight, as a table
audio-scenario: $(BUILD)/engine/scenario
	@cd .. && $(CURDIR)/$< $(CURDIR)/$(BUILD)/scenario.csv && echo "$(BUILD)/scenario.csv"

clean:
	rm -rf $(BUILD)

-include $(shell find $(BUILD)/obj $(BUILD)/engine -name '*.d' 2>/dev/null)
