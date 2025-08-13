# Universal Gaming Hardware Emulator Makefile
# Professional-grade build system for high-performance emulation
#
# Build Configuration:
#   make                    # Standard optimized build
#   make DEBUG=1           # Debug build with symbols
#   make JIT=1             # Enable JIT compilation
#   make PROFILE=1         # Profile-guided optimization build
#   make COVERAGE=1        # Code coverage analysis build
#   make STATIC=1          # Static linking
#   make BENCHMARK=1       # Enable benchmark mode
#   make AVX=1             # Enable AVX/AVX2 vectorization
#   make FAST_MATH=1       # Enable fast math optimizations
#   make ARCH_NATIVE=0     # Disable native architecture targeting
#   make THREAD_SAFE=1     # Enable thread safety features
#
# Targets:
#   make                   # Standard build
#   make optimized         # Production-optimized build
#   make ultra-optimized   # Ultra-optimized build with aggressive flags
#   make jit-optimized     # JIT-enabled optimized build
#   make test              # Build and run tests
#   make benchmark         # Run performance benchmarks
#   make validate          # Validate emulation accuracy
#   make clean             # Clean build artifacts
#   make help              # Show available targets

# Compiler and default flags
CXX ?= g++
AR ?= ar

# Build configuration variables
DEBUG ?= 0
JIT ?= 0
PROFILE ?= 0
COVERAGE ?= 0
STATIC ?= 0
BENCHMARK ?= 0
AVX ?= 0
FAST_MATH ?= 0
ARCH_NATIVE ?= 1
THREAD_SAFE ?= 0

# Project structure
PROJECT_NAME := universal-emulator
SRC_DIR := src
INCLUDE_DIR := include
TEST_DIR := tests
DOCS_DIR := docs

# Version information
VERSION_MAJOR := 1
VERSION_MINOR := 0
VERSION_PATCH := 0
VERSION := $(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_PATCH)

# Base compiler flags
CXXFLAGS_BASE := -std=c++20 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wunused -Wshadow
INCLUDES := -I$(INCLUDE_DIR)

# Optimization flags
ifeq ($(DEBUG),1)
    CXXFLAGS_OPT := -O0 -g3 -ggdb -DDEBUG -fno-omit-frame-pointer
    BUILD_TYPE := debug
else
    CXXFLAGS_OPT := -O3 -DNDEBUG
    BUILD_TYPE := release
    
    # Target architecture optimization
    ifeq ($(ARCH_NATIVE),1)
        CXXFLAGS_OPT += -march=native -mtune=native
    endif
    
    # Additional aggressive optimizations
    CXXFLAGS_OPT += -funroll-loops -fomit-frame-pointer
    
    # Vectorization optimizations
    ifeq ($(AVX),1)
        CXXFLAGS_OPT += -mavx -mavx2 -mfma
    endif
    
    # Fast math optimizations (use with caution for numerical accuracy)
    ifeq ($(FAST_MATH),1)
        CXXFLAGS_OPT += -ffast-math -funsafe-math-optimizations
    endif
endif

# Link-time optimization
ifneq ($(DEBUG),1)
    CXXFLAGS_OPT += -flto
    LDFLAGS += -flto
endif

# JIT compilation support
ifeq ($(JIT),1)
    CXXFLAGS_OPT += -DJIT_X64_SUPPORT -DENABLE_JIT
    # Platform-specific JIT libraries
    ifeq ($(OS),Windows_NT)
        # Windows JIT support (may need additional libraries)
    else
        LDFLAGS += -ljit
    endif
endif

# Thread safety features
ifeq ($(THREAD_SAFE),1)
    CXXFLAGS_OPT += -DTHREAD_SAFE_EMULATION
    LDFLAGS += -pthread
endif

# Profile-guided optimization
ifeq ($(PROFILE),1)
    CXXFLAGS_OPT += -fprofile-generate
    LDFLAGS += -fprofile-generate
endif

# Code coverage
ifeq ($(COVERAGE),1)
    CXXFLAGS_OPT += --coverage -fno-inline -fno-inline-small-functions
    LDFLAGS += --coverage
endif

# Static linking
ifeq ($(STATIC),1)
    LDFLAGS += -static
endif

# Benchmark mode with timing
ifeq ($(BENCHMARK),1)
    CXXFLAGS_OPT += -DBENCHMARK_MODE
endif

# Platform-specific settings
UNAME_S := $(shell uname -s 2>/dev/null || echo Windows)
ifeq ($(UNAME_S),Linux)
    CXXFLAGS_OPT += -pthread
    LDFLAGS += -pthread -ldl -lrt
    SHARED_EXT := .so
    EXECUTABLE_EXT :=
else ifeq ($(UNAME_S),Darwin)
    LDFLAGS += -ldl
    SHARED_EXT := .dylib
    EXECUTABLE_EXT :=
else
    # Windows
    LDFLAGS += -lkernel32 -luser32 -lgdi32 -lwinmm -lole32
    SHARED_EXT := .dll
    EXECUTABLE_EXT := .exe
endif

# Combine all flags
CXXFLAGS := $(CXXFLAGS_BASE) $(CXXFLAGS_OPT) $(INCLUDES)

# Additional compiler and linker flags
LDFLAGS += -lm

# Build directories and paths
BUILD_DIR := build
TARGET_DIR := $(BUILD_DIR)/bin
OBJ_DIR := $(BUILD_DIR)/obj
LIB_DIR := $(BUILD_DIR)/lib

# Platform-specific commands
ifeq ($(OS),Windows_NT)
    MKDIR := if not exist "$(1)" mkdir "$(1)"
    RM := if exist "$(1)" rmdir /s /q "$(1)" 2>nul || echo Directory cleaned
else
    MKDIR := mkdir -p
    RM := rm -rf
endif

# Source files discovery
CORE_SOURCES := $(wildcard $(SRC_DIR)/core/*.cpp)
MEMORY_SOURCES := $(wildcard $(SRC_DIR)/memory/*.cpp)
CPU_SOURCES := $(wildcard $(SRC_DIR)/cpu/*.cpp)
PPU_SOURCES := $(wildcard $(SRC_DIR)/ppu/*.cpp)
APU_SOURCES := $(wildcard $(SRC_DIR)/apu/*.cpp)
JIT_SOURCES := $(wildcard $(SRC_DIR)/jit/*.cpp)
SYSTEM_SOURCES := $(wildcard $(SRC_DIR)/systems/*.cpp)

ALL_SOURCES := $(CORE_SOURCES) $(MEMORY_SOURCES) $(CPU_SOURCES) $(PPU_SOURCES) \
               $(APU_SOURCES) $(JIT_SOURCES) $(SYSTEM_SOURCES)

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
SHARED_LIB := $(LIB_DIR)/lib$(PROJECT_NAME)$(SHARED_EXT)

# Phony targets
.PHONY: all optimized ultra-optimized jit-optimized test benchmark validate clean help directories

# Default target
all: directories $(MAIN_TARGET)

# Specialized build targets matching BSM style
optimized:
	$(MAKE) AVX=1 FAST_MATH=1 all

ultra-optimized:
	$(MAKE) AVX=1 FAST_MATH=1 ARCH_NATIVE=1 all

jit-optimized:
	$(MAKE) JIT=1 AVX=1 FAST_MATH=1 all

# Debug build
debug:
	$(MAKE) DEBUG=1 all

# Profile build
profile:
	$(MAKE) PROFILE=1 all

# Coverage build
coverage:
	$(MAKE) COVERAGE=1 all

# Test target
test: $(TEST_TARGET)
	@echo "Running unit tests..."
	$(TEST_TARGET)

# Benchmark target
benchmark: optimized
	@echo "Running performance benchmarks..."
	$(MAIN_TARGET) --benchmark

# Validation target
validate: $(MAIN_TARGET)
	@echo "Running emulation accuracy validation..."
	$(MAIN_TARGET) --validate

# Create build directories
directories:
ifeq ($(OS),Windows_NT)
	@if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
	@if not exist "$(TARGET_DIR)" mkdir "$(TARGET_DIR)"
	@if not exist "$(OBJ_DIR)" mkdir "$(OBJ_DIR)"
	@if not exist "$(LIB_DIR)" mkdir "$(LIB_DIR)"
	@if not exist "$(OBJ_DIR)\core" mkdir "$(OBJ_DIR)\core"
	@if not exist "$(OBJ_DIR)\memory" mkdir "$(OBJ_DIR)\memory"
	@if not exist "$(OBJ_DIR)\cpu" mkdir "$(OBJ_DIR)\cpu"
	@if not exist "$(OBJ_DIR)\ppu" mkdir "$(OBJ_DIR)\ppu"
	@if not exist "$(OBJ_DIR)\apu" mkdir "$(OBJ_DIR)\apu"
	@if not exist "$(OBJ_DIR)\jit" mkdir "$(OBJ_DIR)\jit"
	@if not exist "$(OBJ_DIR)\systems" mkdir "$(OBJ_DIR)\systems"
	@if not exist "$(OBJ_DIR)\test" mkdir "$(OBJ_DIR)\test"
else
	@mkdir -p $(BUILD_DIR) $(TARGET_DIR) $(OBJ_DIR) $(LIB_DIR)
	@mkdir -p $(OBJ_DIR)/core $(OBJ_DIR)/memory $(OBJ_DIR)/cpu
	@mkdir -p $(OBJ_DIR)/ppu $(OBJ_DIR)/apu $(OBJ_DIR)/jit
	@mkdir -p $(OBJ_DIR)/systems $(OBJ_DIR)/test
endif

# Build rules
$(MAIN_TARGET): $(ALL_OBJECTS) $(MAIN_OBJECT) | directories
	@echo "Linking main executable..."
	$(CXX) $(LDFLAGS) -o $@ $^ -lm
	@echo "Built $(PROJECT_NAME) v$(VERSION) successfully!"

$(TEST_TARGET): $(ALL_OBJECTS) $(TEST_OBJECTS) | directories
	@echo "Linking test executable..."
	$(CXX) $(LDFLAGS) -o $@ $^ -lm

$(STATIC_LIB): $(ALL_OBJECTS) | directories
	@echo "Creating static library..."
	$(AR) rcs $@ $^

$(SHARED_LIB): $(ALL_OBJECTS) | directories
	@echo "Creating shared library..."
	$(CXX) -shared $(LDFLAGS) -o $@ $^ -lm

# Object file compilation rules
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp | directories
	@echo "Compiling $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/test/%.o: $(TEST_DIR)/%.cpp | directories
	@echo "Compiling test $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Library targets
static: $(STATIC_LIB)

shared: $(SHARED_LIB)

libs: static shared

# Code quality and analysis
analyze:
	@echo "Running static code analysis..."
	cppcheck --enable=all --std=c++20 --suppress=missingIncludeSystem $(SRC_DIR) $(INCLUDE_DIR)

lint:
	@echo "Running clang-tidy..."
	find $(SRC_DIR) -name "*.cpp" -exec clang-tidy {} -- $(INCLUDES) \;

format:
	@echo "Formatting code with clang-format..."
	find $(SRC_DIR) $(INCLUDE_DIR) -name "*.cpp" -o -name "*.hpp" | xargs clang-format -i

# Memory checking and sanitizers
valgrind: $(TEST_TARGET)
	@echo "Running tests with Valgrind..."
	valgrind --tool=memcheck --leak-check=full --show-leak-kinds=all $(TEST_TARGET)

sanitize:
	$(MAKE) DEBUG=1 CXXFLAGS="$(CXXFLAGS) -fsanitize=address -fsanitize=undefined" all

# Performance profiling (Linux only)
perf: optimized
	@echo "Running performance analysis..."
ifneq ($(OS),Windows_NT)
	perf record -g $(MAIN_TARGET) --benchmark
	perf report
else
	@echo "Performance profiling not supported on Windows"
endif

# Documentation generation
docs:
	@echo "Generating documentation with Doxygen..."
	@if [ -f Doxyfile ]; then doxygen Doxyfile; else echo "Doxyfile not found"; fi

# Clean targets
clean:
	@echo "Cleaning build files..."
ifeq ($(OS),Windows_NT)
	@if exist "$(BUILD_DIR)" rmdir /s /q "$(BUILD_DIR)" 2>nul || echo Build directory cleaned
else
	rm -rf $(BUILD_DIR)
endif

clean-all: clean
	@echo "Cleaning all generated files..."
	rm -rf $(DOCS_DIR)/html $(DOCS_DIR)/latex coverage_report *.gcov *.gcda *.gcno

# Help target
help:
	@echo "Universal Gaming Hardware Emulator Build System"
	@echo "================================================"
	@echo ""
	@echo "Standard Targets:"
	@echo "  all               - Standard build"
	@echo "  debug             - Debug build with symbols (DEBUG=1)"
	@echo "  optimized         - Optimized build with AVX (AVX=1 FAST_MATH=1)"
	@echo "  ultra-optimized   - Ultra-optimized build (AVX=1 FAST_MATH=1 ARCH_NATIVE=1)"
	@echo "  jit-optimized     - JIT-enabled optimized build (JIT=1 AVX=1 FAST_MATH=1)"
	@echo ""
	@echo "Feature Flags (can be combined):"
	@echo "  DEBUG=1           - Enable debug symbols and assertions"
	@echo "  JIT=1             - Enable JIT compilation support"
	@echo "  PROFILE=1         - Enable profile-guided optimization"
	@echo "  COVERAGE=1        - Enable code coverage analysis"
	@echo "  STATIC=1          - Static linking"
	@echo "  BENCHMARK=1       - Enable benchmark mode"
	@echo "  AVX=1             - Enable AVX/AVX2 vectorization"
	@echo "  FAST_MATH=1       - Enable fast math optimizations"
	@echo "  ARCH_NATIVE=0     - Disable native architecture targeting"
	@echo "  THREAD_SAFE=1     - Enable thread safety features"
	@echo ""
	@echo "Library Targets:"
	@echo "  static            - Build static library"
	@echo "  shared            - Build shared library"
	@echo "  libs              - Build both libraries"
	@echo ""
	@echo "Testing & Quality:"
	@echo "  test              - Build and run unit tests"
	@echo "  benchmark         - Run performance benchmarks"
	@echo "  validate          - Validate emulation accuracy"
	@echo "  analyze           - Run static code analysis"
	@echo "  lint              - Run clang-tidy"
	@echo "  format            - Format code with clang-format"
	@echo "  valgrind          - Run with Valgrind memory checking"
	@echo "  sanitize          - Build with address/undefined sanitizers"
	@echo ""
	@echo "Documentation & Profiling:"
	@echo "  docs              - Generate Doxygen documentation"
	@echo "  perf              - Run performance profiling (Linux only)"
	@echo ""
	@echo "Cleanup:"
	@echo "  clean             - Remove build artifacts"
	@echo "  clean-all         - Remove all generated files"
	@echo ""
	@echo "Examples:"
	@echo "  make                          # Standard build"
	@echo "  make DEBUG=1                  # Debug build"
	@echo "  make JIT=1 AVX=1             # JIT build with vectorization"
	@echo "  make ultra-optimized          # Maximum optimization"
	@echo "  make test COVERAGE=1          # Run tests with coverage"

# Configuration display
config:
	@echo "Build Configuration:"
	@echo "  Project:           $(PROJECT_NAME) v$(VERSION)"
	@echo "  Compiler:          $(CXX)"
	@echo "  C++ Standard:      C++20"
	@echo "  Build Type:        $(BUILD_TYPE)"
	@echo "  Debug:             $(DEBUG)"
	@echo "  JIT Support:       $(JIT)"
	@echo "  AVX Optimizations: $(AVX)"
	@echo "  Fast Math:         $(FAST_MATH)"
	@echo "  Target Native:     $(ARCH_NATIVE)"
	@echo "  Thread Safe:       $(THREAD_SAFE)"
	@echo "  Platform:          $(UNAME_S)"
	@echo "  Compiler Flags:    $(CXXFLAGS)"
	@echo "  Linker Flags:      $(LDFLAGS)"