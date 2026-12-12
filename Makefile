CXX ?= c++
CXXFLAGS ?= -O3 -std=c++17 -Wall -Wextra -Wpedantic
DEPFLAGS := -MMD -MP
THREAD_FLAGS ?= -pthread
BUILD := build

BINARIES := $(BUILD)/runner $(BUILD)/engine_test $(BUILD)/web_check $(BUILD)/web.o
ifneq ($(wildcard src/tests/policy_test.cpp),)
BINARIES += $(BUILD)/policy_test
endif
ifneq ($(wildcard src/cli/tournament.cpp),)
BINARIES += $(BUILD)/tournament
endif
ifneq ($(wildcard src/cli/play_engine.cpp),)
BINARIES += $(BUILD)/play_engine
endif

DEPS := $(wildcard $(BUILD)/*.d)

.PHONY: all test verify-archive bench play clean

all: $(BINARIES)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/engine_test: src/tests/engine_test.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -MF $(BUILD)/engine_test.d $< -o $@

$(BUILD)/policy_test: src/tests/policy_test.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -MF $(BUILD)/policy_test.d $< -o $@

$(BUILD)/runner: src/cli/runner.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -MF $(BUILD)/runner.d $< -o $@

$(BUILD)/tournament: src/cli/tournament.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(THREAD_FLAGS) $(DEPFLAGS) -MF $(BUILD)/tournament.d $< -o $@

$(BUILD)/web.o: src/cli/web.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -MF $(BUILD)/web.d -c $< -o $@

$(BUILD)/web_check: src/tests/web_check.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -MF $(BUILD)/web_check.d $< -o $@

$(BUILD)/play_engine: src/cli/play_engine.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -MF $(BUILD)/play_engine.d $< -o $@

-include $(DEPS)

test: all
	./$(BUILD)/engine_test
	@if [ -x ./$(BUILD)/policy_test ]; then ./$(BUILD)/policy_test; else echo "note: src/tests/policy_test.cpp not present yet; skipped"; fi
	./$(BUILD)/web_check
	node --check scripts/check_web.mjs
	python3 scripts/analyze.py --self-test

verify-archive: | $(BUILD)
	(cd archive && shasum -a 256 -c v2/results/finalists.sha256)
	$(CXX) -O2 -std=c++17 archive/v2/arena-test.cpp -o $(BUILD)/archive_arena_test
	./$(BUILD)/archive_arena_test

bench: all
	bash scripts/run_v3_eval.sh

play: $(BUILD)/play_engine
	python3 scripts/play_server.py

clean:
	rm -rf $(BUILD)
