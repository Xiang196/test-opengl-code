# gltest -- a small workspace for experimenting with C++ / OpenGL 3.3.
#
#   make                  build examples and tests (debug)
#   make run              build + run the most recently modified example
#   make run EXAMPLE=plasma ARGS="--headless --screenshot plasma.png"
#   make test             run all tests
#   make screenshots      render example PNGs without a window
#   make CONFIG=release   optimized build in build/release
#   make CONFIG=asan      ASan/UBSan build in build/asan
#   make clean            remove the whole build/ tree

.DEFAULT_GOAL := all

CXX ?= g++
CC ?= cc

CONFIG ?= debug
BUILD_ROOT ?= build
BUILD := $(BUILD_ROOT)/$(CONFIG)

# `make run` picks the example source with the newest modification time.
LATEST_EXAMPLE := $(patsubst examples/%.cpp,%,$(firstword $(shell ls -t examples/*.cpp 2>/dev/null)))
EXAMPLE ?= $(LATEST_EXAMPLE)
RUN_BIN := $(if $(EXAMPLE),$(BUILD)/bin/$(EXAMPLE),)
ARGS ?=
TESTOPTS ?=
WARNINGS_AS_ERRORS ?= 0

ifeq ($(filter $(CONFIG),debug release asan),)
$(error Unknown CONFIG '$(CONFIG)'; use debug, release or asan)
endif

TEST_MAIN_SRC := src/test_main.cpp
LIB_SRCS := $(filter-out $(TEST_MAIN_SRC),$(wildcard src/*.cpp))

EXAMPLE_NAMES := $(sort $(notdir $(basename $(wildcard examples/*.cpp))))
TEST_NAMES := $(sort $(notdir $(basename $(wildcard tests/*.cpp))))
EXAMPLE_BINS := $(addprefix $(BUILD)/bin/,$(EXAMPLE_NAMES))
TEST_BIN := $(BUILD)/bin/gltest_tests

LIB_OBJS := $(patsubst src/%.cpp,$(BUILD)/obj/src/%.o,$(LIB_SRCS))
TEST_MAIN_OBJ := $(BUILD)/obj/src/test_main.o
GLAD_OBJ := $(BUILD)/obj/third_party/glad/src/gl.o
EXAMPLE_OBJS := $(patsubst examples/%.cpp,$(BUILD)/obj/examples/%.o,$(wildcard examples/*.cpp))
TEST_SOURCES := $(wildcard tests/*.cpp)
TEST_OBJS := $(patsubst tests/%.cpp,$(BUILD)/obj/tests/%.o,$(TEST_SOURCES))
TEST_MANIFEST := $(BUILD)/tests.sources
ALL_OBJS := $(LIB_OBJS) $(TEST_MAIN_OBJ) $(GLAD_OBJ) $(EXAMPLE_OBJS) $(TEST_OBJS)
ASCII_SRCS := $(wildcard src/*.cpp include/gltest/*.hpp tests/*.cpp examples/*.cpp) \
              $(wildcard assets/shaders/*.vert assets/shaders/*.frag)

INCLUDES := -Iinclude -Ithird_party/glad/include -Ithird_party/stb
DEFINES := -DGLTEST_ASSET_DIR=\"$(abspath assets)\"
CPPFLAGS := $(INCLUDES) $(DEFINES) -MMD -MP
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Wshadow
CFLAGS := -std=c11 -Wall -Wextra

ifeq ($(CONFIG),debug)
CXXFLAGS += -O0 -g3
CFLAGS += -O0 -g3
else ifeq ($(CONFIG),release)
CXXFLAGS += -O2 -g -DNDEBUG
CFLAGS += -O2 -g
else ifeq ($(CONFIG),asan)
CXXFLAGS += -O1 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
CFLAGS += -O1 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

ifeq ($(WARNINGS_AS_ERRORS),1)
CXXFLAGS += -Werror
CFLAGS += -Werror
endif

LDLIBS := -lGL -lX11 -ldl

.PHONY: all examples tests run test screenshots list info check-ascii clean clean-config format help FORCE

all: examples tests

examples: $(EXAMPLE_BINS)
tests: $(TEST_BIN)

# --- link rules -------------------------------------------------------------

$(EXAMPLE_BINS): $(BUILD)/bin/%: $(BUILD)/obj/examples/%.o $(LIB_OBJS) $(GLAD_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(TEST_BIN): $(TEST_MANIFEST) $(TEST_OBJS) $(TEST_MAIN_OBJ) $(LIB_OBJS) $(GLAD_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) $(TEST_OBJS) $(TEST_MAIN_OBJ) $(LIB_OBJS) $(GLAD_OBJ) $(LDLIBS) -o $@

# Relink the test runner when tests are added or removed (the object list is
# otherwise invisible to make).
FORCE:
$(TEST_MANIFEST): FORCE
	@mkdir -p $(dir $@)
	@printf '%s\n' $(TEST_SOURCES) > $@.new
	@if cmp -s $@.new $@; then rm -f $@.new; else mv $@.new $@; fi

# --- compile rules ----------------------------------------------------------

$(BUILD)/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(GLAD_OBJ): third_party/glad/src/gl.c
	@mkdir -p $(dir $@)
	$(CC) $(INCLUDES) -O2 -w -c $< -o $@

# --- convenience targets ----------------------------------------------------

run: $(RUN_BIN)
	@if [ -z "$(EXAMPLE)" ]; then echo "error: no examples found in examples/" >&2; exit 1; fi
	@printf '==> running %s\n' '$(EXAMPLE)'
	@$(BUILD)/bin/$(EXAMPLE) $(ARGS)

test: $(TEST_BIN)
	@$(TEST_BIN) $(TESTOPTS)

screenshots: $(BUILD)/bin/triangle $(BUILD)/bin/plasma
	@mkdir -p $(BUILD)/screenshots
	$(BUILD)/bin/triangle --headless --frames 30 --screenshot $(BUILD)/screenshots/triangle.png
	$(BUILD)/bin/plasma --headless --frames 60 --screenshot $(BUILD)/screenshots/plasma.png
	@printf 'wrote %s/screenshots/{triangle,plasma}.png\n' '$(BUILD)'

list:
	@printf 'examples: %s\n' '$(EXAMPLE_NAMES)'
	@printf 'tests:    %s\n' '$(TEST_NAMES)'

info:
	@printf 'config:   %s\n' '$(CONFIG)'
	@printf 'build:    %s\n' '$(BUILD)'
	@printf 'examples: %s\n' '$(EXAMPLE_NAMES)'
	@printf 'newest:   %s\n' '$(if $(LATEST_EXAMPLE),$(LATEST_EXAMPLE),none)'
	@printf 'run:      %s\n' '$(if $(EXAMPLE),$(EXAMPLE),none)'
	@printf 'tests:    %s\n' '$(TEST_NAMES)'
	@printf 'compiler: %s\n' '$(CXX)'
	@$(CXX) --version | head -n 1

# Project sources are ASCII-only so they can be opened in any editor, diff
# cleanly and avoid encoding surprises in build logs. README files are exempt.
check-ascii:
	@if LC_ALL=C grep -n '[^[:print:][:space:]]' $(ASCII_SRCS); then \
		printf 'error: non-ASCII characters found in project source files\n' >&2; \
		exit 1; \
	fi
	@printf 'project source files are ASCII-only\n'

clean:
	rm -rf $(BUILD_ROOT)

clean-config:
	rm -rf $(BUILD)

format:
	@command -v clang-format >/dev/null 2>&1 || { echo "clang-format not found"; exit 1; }
	clang-format -i $(LIB_SRCS) $(TEST_MAIN_SRC) $(wildcard examples/*.cpp) $(wildcard tests/*.cpp) $(wildcard include/gltest/*.hpp)

help:
	@printf 'gltest -- OpenGL 3.3 playground\n\n'
	@printf 'Targets:\n'
	@printf '  all                 build examples and tests (default)\n'
	@printf '  run                 build + run the newest modified example (or EXAMPLE) with ARGS\n'
	@printf '  test                build and run the tests with TESTOPTS\n'
	@printf '  screenshots         render headless PNGs into $(BUILD)/screenshots\n'
	@printf '  list                list examples and tests\n'
	@printf '  info                show build configuration\n'
	@printf '  check-ascii         fail if sources contain non-ASCII characters\n'
	@printf '  clean               remove build/\n'
	@printf '  format              run clang-format over the sources\n\n'
	@printf 'Variables:\n'
	@printf '  CONFIG=debug|release|asan   build configuration (default: debug)\n'
	@printf '  EXAMPLE=<name>              example for "make run" (default: newest modified)\n'
	@printf '  ARGS="..."                  arguments passed by "make run"\n'
	@printf '  TESTOPTS="..."              arguments passed by "make test"\n'
	@printf '  WARNINGS_AS_ERRORS=1        add -Werror\n'

-include $(ALL_OBJS:.o=.d)
