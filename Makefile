# Universal Gaming Hardware Emulator Makefile
# Professional-grade build system for high-performance emulation

# Compiler and tools
CXX := g++
AR := ar
MKDIR := mkdir -p
RM := rm -rf

# Project structure
PROJECT_NAME := universal-emulator
SRC_DIR := src
INCLUDE_DIR := include
BUILD_DIR := build
TEST_DIR := tests
DOCS_DIR := docs
TARGET_DIR := $(BUILD_DIR)/bin
OBJ_DIR := $(BUILD_DIR)/obj
LIB_DIR := $(BUILD_DIR)/lib

# Version information
VERSION_MAJOR := 1
VERSION_MINOR := 0
VERSION_PATCH := 0
VERSION := $(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_PATCH)

# Compiler flags
CXXSTD := -std=c++20
OPTIMIZATION := -O3 -march=native -mtune=native
WARNINGS := -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wunused -Wshadow
DEBUG_FLAGS := -g3 -ggdb -DDEBUG
RELEASE_FLAGS := -DNDEBUG -flto
INCLUDE_FLAGS := -I$(INCLUDE_DIR)

# Platform-specific commands
ifeq ($(OS), Windows_NT)
    RM := rmdir /s /q
    MKDIR := mkdir
    CAT := type
else
    RM := rm -rf
    MKDIR := mkdir -p
    CAT := cat
endif
# Advanced optimization flags
FAST_MATH := -ffast-math -funsafe-math-optimizations
INLINE_FLAGS := -finline-functions -finline-limit=300
VECTORIZATION := -ftree-vectorize -fvectorize-slp-aggressive
PROFILE_FLAGS := -fprofile-generate -fprofile-use=default.profdata

# Architecture-specific optimizations
ifeq ($(OS), Windows_NT)
    ARCH_FLAGS := -msse4.2 -mavx2 -mfma
else
    ifeq ($(shell uname -m), x86_64)
        ARCH_FLAGS := -msse4.2 -mavx2 -mfma
    endif
endif

# Build configuration
BUILD_TYPE ?= Release
ifeq ($(BUILD_TYPE), Debug)
    CXXFLAGS := $(CXXSTD) $(WARNINGS) $(DEBUG_FLAGS) $(INCLUDE_FLAGS)
else ifeq ($(BUILD_TYPE), Profile)
    CXXFLAGS := $(CXXSTD) $(OPTIMIZATION) $(WARNINGS) $(PROFILE_FLAGS) $(INCLUDE_FLAGS) $(ARCH_FLAGS)
else ifeq ($(BUILD_TYPE), Fast)
    CXXFLAGS := $(CXXSTD) $(OPTIMIZATION) $(FAST_MATH) $(INLINE_FLAGS) $(VECTORIZATION) $(INCLUDE_FLAGS) $(ARCH_FLAGS) -DFAST_BUILD
else
    CXXFLAGS := $(CXXSTD) $(OPTIMIZATION) $(WARNINGS) $(RELEASE_FLAGS) $(INCLUDE_FLAGS) $(ARCH_FLAGS)
endif

# Link flags
LDFLAGS := -pthread
LIBS := -lm

# Add platform-specific libraries
ifeq ($(OS), Windows_NT)
    LIBS += -lkernel32 -luser32 -lgdi32
    EXECUTABLE_EXT := .exe
else
    LIBS += -ldl
    EXECUTABLE_EXT :=
endif

# Add LZ4 compression support (optional)
# LIBS += -llz4

# JIT compilation support
ifeq ($(OS), Windows_NT)
    CXXFLAGS += -DJIT_X64_SUPPORT
    # Note: JIT libraries may need to be installed separately on Windows
else
    ifeq ($(shell uname -m), x86_64)
        CXXFLAGS += -DJIT_X64_SUPPORT
        LIBS += -ljit
    endif
endif

# Source files
CORE_SOURCES := $(wildcard $(SRC_DIR)/core/*.cpp)
MEMORY_SOURCES := $(wildcard $(SRC_DIR)/memory/*.cpp)
CPU_SOURCES := $(wildcard $(SRC_DIR)/cpu/*.cpp)
PPU_SOURCES := $(wildcard $(SRC_DIR)/ppu/*.cpp)
APU_SOURCES := $(wildcard $(SRC_DIR)/apu/*.cpp)
JIT_SOURCES := $(wildcard $(SRC_DIR)/jit/*.cpp)
SYSTEM_SOURCES := $(wildcard $(SRC_DIR)/systems/*.cpp)
UTIL_SOURCES := $(wildcard $(SRC_DIR)/util/*.cpp)

ALL_SOURCES := $(CORE_SOURCES) $(MEMORY_SOURCES) $(CPU_SOURCES) $(PPU_SOURCES) \
               $(APU_SOURCES) $(JIT_SOURCES) $(SYSTEM_SOURCES) $(UTIL_SOURCES)

# Object files
ALL_OBJECTS := $(ALL_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)

# Main executable
MAIN_SOURCE := $(SRC_DIR)/main.cpp
MAIN_OBJECT := $(OBJ_DIR)/main.o
MAIN_TARGET := $(TARGET_DIR)/$(PROJECT_NAME)$(EXECUTABLE_EXT)

# Test executable
TEST_SOURCES := $(wildcard $(TEST_DIR)/*.cpp)
TEST_OBJECTS := $(TEST_SOURCES:$(TEST_DIR)/%.cpp=$(OBJ_DIR)/test/%.o)
TEST_TARGET := $(TARGET_DIR)/test_$(PROJECT_NAME)$(EXECUTABLE_EXT)

# Static library
STATIC_LIB := $(LIB_DIR)/lib$(PROJECT_NAME).a

# Shared library
SHARED_LIB := $(LIB_DIR)/lib$(PROJECT_NAME).so

# Default target
.PHONY: all
all: directories $(MAIN_TARGET)

# Debug build
.PHONY: debug
debug:
	$(MAKE) BUILD_TYPE=Debug all

# Release build  
.PHONY: release
release:
	$(MAKE) BUILD_TYPE=Release all

# Profile build with PGO
.PHONY: profile
profile:
	$(MAKE) BUILD_TYPE=Profile all

# Fast build for development
.PHONY: fast
fast:
	$(MAKE) BUILD_TYPE=Fast all

# Create directories
.PHONY: directories
directories:
	$(MKDIR) $(BUILD_DIR) $(TARGET_DIR) $(OBJ_DIR) $(LIB_DIR)
	$(MKDIR) $(OBJ_DIR)/core $(OBJ_DIR)/memory $(OBJ_DIR)/cpu
	$(MKDIR) $(OBJ_DIR)/ppu $(OBJ_DIR)/apu $(OBJ_DIR)/jit
	$(MKDIR) $(OBJ_DIR)/systems $(OBJ_DIR)/util $(OBJ_DIR)/test

# Main executable
$(MAIN_TARGET): $(ALL_OBJECTS) $(MAIN_OBJECT)
	@echo "Linking main executable..."
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)
	@echo "Built $(PROJECT_NAME) v$(VERSION)"

# Static library
$(STATIC_LIB): $(ALL_OBJECTS)
	@echo "Creating static library..."
	$(AR) rcs $@ $^

# Shared library
$(SHARED_LIB): $(ALL_OBJECTS)
	@echo "Creating shared library..."
	$(CXX) -shared $(LDFLAGS) -o $@ $^ $(LIBS)

# Test executable
$(TEST_TARGET): $(ALL_OBJECTS) $(TEST_OBJECTS)
	@echo "Linking test executable..."
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)

# Object file compilation
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@echo "Compiling $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/test/%.o: $(TEST_DIR)/%.cpp
	@echo "Compiling test $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Advanced build targets

# Profile-guided optimization build
.PHONY: pgo
pgo: clean
	@echo "Building with profile generation..."
	$(MAKE) BUILD_TYPE=Profile CXXFLAGS="$(CXXFLAGS) -fprofile-generate" all
	@echo "Running profiling workload..."
	$(MAIN_TARGET) --profile-run
	@echo "Building optimized version..."
	$(MAKE) clean-objects
	$(MAKE) BUILD_TYPE=Profile CXXFLAGS="$(CXXFLAGS) -fprofile-use" all

# Link-time optimization build
.PHONY: lto
lto:
	$(MAKE) CXXFLAGS="$(CXXFLAGS) -flto" LDFLAGS="$(LDFLAGS) -flto" all

# Sanitizer builds
.PHONY: asan
asan:
	$(MAKE) BUILD_TYPE=Debug CXXFLAGS="$(CXXFLAGS) -fsanitize=address -fno-omit-frame-pointer" \
		LDFLAGS="$(LDFLAGS) -fsanitize=address" all

.PHONY: tsan
tsan:
	$(MAKE) BUILD_TYPE=Debug CXXFLAGS="$(CXXFLAGS) -fsanitize=thread" \
		LDFLAGS="$(LDFLAGS) -fsanitize=thread" all

.PHONY: ubsan
ubsan:
	$(MAKE) BUILD_TYPE=Debug CXXFLAGS="$(CXXFLAGS) -fsanitize=undefined" \
		LDFLAGS="$(LDFLAGS) -fsanitize=undefined" all

# Memory sanitizer
.PHONY: msan
msan:
	$(MAKE) BUILD_TYPE=Debug CXXFLAGS="$(CXXFLAGS) -fsanitize=memory -fno-omit-frame-pointer" \
		LDFLAGS="$(LDFLAGS) -fsanitize=memory" all

# Testing targets
.PHONY: test
test: $(TEST_TARGET)
	@echo "Running unit tests..."
	$(TEST_TARGET)

.PHONY: test-valgrind
test-valgrind: $(TEST_TARGET)
	@echo "Running tests with Valgrind..."
	valgrind --tool=memcheck --leak-check=full --show-leak-kinds=all $(TEST_TARGET)

.PHONY: test-coverage
test-coverage:
	$(MAKE) BUILD_TYPE=Debug CXXFLAGS="$(CXXFLAGS) --coverage" \
		LDFLAGS="$(LDFLAGS) --coverage" test
	@echo "Generating coverage report..."
	gcov $(ALL_SOURCES)
	lcov --capture --directory . --output-file coverage.info
	genhtml coverage.info --output-directory coverage_report

# Benchmarking
.PHONY: benchmark
benchmark: release
	@echo "Running performance benchmarks..."
	$(MAIN_TARGET) --benchmark --iterations=1000

.PHONY: benchmark-profile
benchmark-profile: profile
	@echo "Running profiled benchmarks..."
	$(MAIN_TARGET) --benchmark --profile --iterations=10000

# Compiler flags based on build type
ifeq ($(BUILD_TYPE), Debug)
    CXXFLAGS := $(CXXSTD) $(WARNINGS) $(DEBUG_FLAGS) $(INCLUDE_FLAGS)
else ifeq ($(BUILD_TYPE), Profile)
    CXXFLAGS := $(CXXSTD) $(OPTIMIZATION) $(WARNINGS) $(PROFILE_FLAGS) $(INCLUDE_FLAGS) $(ARCH_FLAGS)
else
    CXXFLAGS := $(CXXSTD) $(OPTIMIZATION) $(WARNINGS) $(RELEASE_FLAGS) $(INCLUDE_FLAGS) $(ARCH_FLAGS) $(FAST_MATH) $(INLINE_FLAGS) $(VECTORIZATION)
endif

# Linker flags
LDFLAGS := -pthread
LIBS := -lm

# Platform-specific settings
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S), Linux)
    LIBS += -ldl -lrt
    SHARED_EXT := .so
endif
ifeq ($(UNAME_S), Darwin)
    LIBS += -ldl
    SHARED_EXT := .dylib
endif
ifeq ($(OS), Windows_NT)
    LIBS += -lwinmm -lole32
    SHARED_EXT := .dll
endif

# Source files
CORE_SOURCES := $(wildcard $(SRC_DIR)/core/*.cpp)
MEMORY_SOURCES := $(wildcard $(SRC_DIR)/memory/*.cpp)
CPU_SOURCES := $(wildcard $(SRC_DIR)/cpu/*.cpp)
PPU_SOURCES := $(wildcard $(SRC_DIR)/ppu/*.cpp)
APU_SOURCES := $(wildcard $(SRC_DIR)/apu/*.cpp)
JIT_SOURCES := $(wildcard $(SRC_DIR)/jit/*.cpp)
SYSTEMS_SOURCES := $(wildcard $(SRC_DIR)/systems/*.cpp)
MAIN_SOURCE := $(SRC_DIR)/main.cpp

ALL_SOURCES := $(CORE_SOURCES) $(MEMORY_SOURCES) $(CPU_SOURCES) $(PPU_SOURCES) \
               $(APU_SOURCES) $(JIT_SOURCES) $(SYSTEMS_SOURCES)

# Object files
CORE_OBJECTS := $(CORE_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)
MEMORY_OBJECTS := $(MEMORY_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)
CPU_OBJECTS := $(CPU_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)
PPU_OBJECTS := $(PPU_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)
APU_OBJECTS := $(APU_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)
JIT_OBJECTS := $(JIT_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)
SYSTEMS_OBJECTS := $(SYSTEMS_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)
MAIN_OBJECT := $(MAIN_SOURCE:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)

ALL_OBJECTS := $(ALL_SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)

# Test files
TEST_SOURCES := $(wildcard $(TEST_DIR)/*.cpp)
TEST_OBJECTS := $(TEST_SOURCES:$(TEST_DIR)/%.cpp=$(OBJ_DIR)/test_%.o)

# Targets
MAIN_TARGET := $(TARGET_DIR)/$(PROJECT_NAME)
LIB_TARGET := $(LIB_DIR)/lib$(PROJECT_NAME).a
SHARED_TARGET := $(LIB_DIR)/lib$(PROJECT_NAME)$(SHARED_EXT)
TEST_TARGET := $(TARGET_DIR)/test_$(PROJECT_NAME)

# Default target
.PHONY: all
all: $(MAIN_TARGET)

# Create directories
$(BUILD_DIR) $(TARGET_DIR) $(OBJ_DIR) $(LIB_DIR):
	$(MKDIR) $@

$(OBJ_DIR)/core $(OBJ_DIR)/memory $(OBJ_DIR)/cpu $(OBJ_DIR)/ppu $(OBJ_DIR)/apu $(OBJ_DIR)/jit $(OBJ_DIR)/systems:
	$(MKDIR) $@

# Compilation rules
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp | $(OBJ_DIR) $(OBJ_DIR)/core $(OBJ_DIR)/memory $(OBJ_DIR)/cpu $(OBJ_DIR)/ppu $(OBJ_DIR)/apu $(OBJ_DIR)/jit $(OBJ_DIR)/systems
	@echo "Compiling $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/test_%.o: $(TEST_DIR)/%.cpp | $(OBJ_DIR)
	@echo "Compiling test $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Main executable
$(MAIN_TARGET): $(ALL_OBJECTS) $(MAIN_OBJECT) | $(TARGET_DIR)
	@echo "Linking main executable..."
	$(CXX) $(ALL_OBJECTS) $(MAIN_OBJECT) -o $@ $(LDFLAGS) $(LIBS)
	@echo "Built $(MAIN_TARGET)"

# Static library
$(LIB_TARGET): $(ALL_OBJECTS) | $(LIB_DIR)
	@echo "Creating static library..."
	$(AR) rcs $@ $(ALL_OBJECTS)
	@echo "Built $(LIB_TARGET)"

# Shared library
$(SHARED_TARGET): $(ALL_OBJECTS) | $(LIB_DIR)
	@echo "Creating shared library..."
	$(CXX) -shared $(ALL_OBJECTS) -o $@ $(LDFLAGS) $(LIBS)
	@echo "Built $(SHARED_TARGET)"

# Test executable
$(TEST_TARGET): $(ALL_OBJECTS) $(TEST_OBJECTS) | $(TARGET_DIR)
	@echo "Linking test executable..."
	$(CXX) $(ALL_OBJECTS) $(TEST_OBJECTS) -o $@ $(LDFLAGS) $(LIBS)
	@echo "Built $(TEST_TARGET)"

# Build targets
.PHONY: debug release profile
debug:
	$(MAKE) BUILD_TYPE=Debug

release:
	$(MAKE) BUILD_TYPE=Release

profile:
	$(MAKE) BUILD_TYPE=Profile

# Library targets
.PHONY: static shared libs
static: $(LIB_TARGET)

shared: $(SHARED_TARGET)

libs: static shared

# Test targets
.PHONY: tests run-tests
tests: $(TEST_TARGET)

run-tests: tests
	@echo "Running tests..."
	./$(TEST_TARGET)

# Code analysis and quality
.PHONY: analyze lint format
analyze:
	@echo "Running static analysis..."
	cppcheck --enable=all --std=c++20 --suppress=missingIncludeSystem $(SRC_DIR) $(INCLUDE_DIR)

lint:
	@echo "Running clang-tidy..."
	find $(SRC_DIR) -name "*.cpp" -exec clang-tidy {} -- $(INCLUDE_FLAGS) \;

format:
	@echo "Formatting code..."
	find $(SRC_DIR) $(INCLUDE_DIR) -name "*.cpp" -o -name "*.hpp" | xargs clang-format -i

# Performance profiling
.PHONY: perf benchmark
perf: profile
	@echo "Running performance analysis..."
	perf record -g ./$(MAIN_TARGET)
	perf report

benchmark: release
	@echo "Running benchmarks..."
	./$(MAIN_TARGET) --benchmark

# Memory analysis
.PHONY: valgrind sanitize
valgrind: debug
	@echo "Running Valgrind..."
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./$(MAIN_TARGET)

sanitize:
	$(MAKE) CXXFLAGS="$(CXXFLAGS) -fsanitize=address -fsanitize=undefined"

# Documentation
.PHONY: docs
docs:
	@echo "Generating documentation..."
	doxygen Doxyfile
	@echo "Documentation generated in $(DOCS_DIR)/html/"

# Installation
PREFIX ?= /usr/local
.PHONY: install uninstall
install: $(MAIN_TARGET) $(LIB_TARGET) $(SHARED_TARGET)
	@echo "Installing $(PROJECT_NAME)..."
	install -d $(PREFIX)/bin
	install -d $(PREFIX)/lib
	install -d $(PREFIX)/include/$(PROJECT_NAME)
	install -m 755 $(MAIN_TARGET) $(PREFIX)/bin/
	install -m 644 $(LIB_TARGET) $(PREFIX)/lib/
	install -m 755 $(SHARED_TARGET) $(PREFIX)/lib/
	cp -r $(INCLUDE_DIR)/* $(PREFIX)/include/$(PROJECT_NAME)/
	@echo "Installation complete"

uninstall:
	@echo "Uninstalling $(PROJECT_NAME)..."
	$(RM) $(PREFIX)/bin/$(PROJECT_NAME)
	$(RM) $(PREFIX)/lib/lib$(PROJECT_NAME).*
	$(RM) $(PREFIX)/include/$(PROJECT_NAME)
	@echo "Uninstall complete"

# Packaging
.PHONY: package
package: release
	@echo "Creating package..."
	$(MKDIR) $(PROJECT_NAME)-$(VERSION)
	cp -r $(SRC_DIR) $(INCLUDE_DIR) $(TEST_DIR) $(DOCS_DIR) Makefile README.md $(PROJECT_NAME)-$(VERSION)/
	cp $(MAIN_TARGET) $(LIB_TARGET) $(SHARED_TARGET) $(PROJECT_NAME)-$(VERSION)/
	tar -czf $(PROJECT_NAME)-$(VERSION).tar.gz $(PROJECT_NAME)-$(VERSION)
	$(RM) $(PROJECT_NAME)-$(VERSION)
	@echo "Package created: $(PROJECT_NAME)-$(VERSION).tar.gz"

# Dependency tracking
-include $(ALL_OBJECTS:.o=.d)
-include $(MAIN_OBJECT:.o=.d)
-include $(TEST_OBJECTS:.o=.d)

$(OBJ_DIR)/%.d: $(SRC_DIR)/%.cpp | $(OBJ_DIR) $(OBJ_DIR)/core $(OBJ_DIR)/memory $(OBJ_DIR)/cpu $(OBJ_DIR)/ppu $(OBJ_DIR)/apu $(OBJ_DIR)/jit $(OBJ_DIR)/systems
	@echo "Generating dependencies for $<..."
	@$(CXX) $(CXXFLAGS) -MM -MT $(OBJ_DIR)/$*.o -MF $@ $<

# Clean targets
.PHONY: clean clean-all distclean
clean:
	@echo "Cleaning build files..."
ifeq ($(OS), Windows_NT)
	if exist build $(RM) build
else
	$(RM) $(BUILD_DIR)
endif

clean-all: clean
	@echo "Cleaning all generated files..."
	$(RM) $(DOCS_DIR)/html $(DOCS_DIR)/latex

distclean: clean-all
	@echo "Cleaning distribution files..."
	$(RM) *.tar.gz *.profdata

# Help target
.PHONY: help
help:
	@echo "Universal Gaming Hardware Emulator Build System"
	@echo "================================================"
	@echo ""
	@echo "Build Targets:"
	@echo "  all          - Build main executable (default)"
	@echo "  debug        - Build with debug flags"
	@echo "  release      - Build with optimization flags"
	@echo "  profile      - Build with profiling enabled"
	@echo "  static       - Build static library"
	@echo "  shared       - Build shared library"
	@echo "  libs         - Build both static and shared libraries"
	@echo ""
	@echo "Test Targets:"
	@echo "  tests        - Build test executable"
	@echo "  run-tests    - Build and run tests"
	@echo ""
	@echo "Quality Targets:"
	@echo "  analyze      - Run static code analysis"
	@echo "  lint         - Run clang-tidy linter"
	@echo "  format       - Format code with clang-format"
	@echo "  valgrind     - Run with Valgrind memory checking"
	@echo "  sanitize     - Build with address/undefined sanitizers"
	@echo ""
	@echo "Performance Targets:"
	@echo "  perf         - Run performance profiling"
	@echo "  benchmark    - Run benchmarks"
	@echo ""
	@echo "Documentation:"
	@echo "  docs         - Generate Doxygen documentation"
	@echo ""
	@echo "Installation:"
	@echo "  install      - Install to system (PREFIX=/usr/local)"
	@echo "  uninstall    - Remove from system"
	@echo "  package      - Create distribution package"
	@echo ""
	@echo "Cleanup:"
	@echo "  clean        - Remove build files"
	@echo "  clean-all    - Remove build and documentation files"
	@echo "  distclean    - Remove all generated files"
	@echo ""
	@echo "Configuration:"
	@echo "  BUILD_TYPE={Debug|Release|Profile} - Set build configuration"
	@echo "  PREFIX=<path>                      - Set installation prefix"

# Print configuration
.PHONY: config
config:
	@echo "Build Configuration:"
	@echo "  Project:      $(PROJECT_NAME) v$(VERSION)"
	@echo "  Build Type:   $(BUILD_TYPE)"
	@echo "  Compiler:     $(CXX)"
	@echo "  C++ Standard: $(CXXSTD)"
	@echo "  Flags:        $(CXXFLAGS)"
	@echo "  Linker Flags: $(LDFLAGS)"
	@echo "  Libraries:    $(LIBS)"
	@echo "  Platform:     $(UNAME_S)"
