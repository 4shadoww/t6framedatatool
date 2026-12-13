BUILD_DIR=build
3RDPARTY_DIR=3rdparty
BUILD_DIR_RELEASE=$(BUILD_DIR)/release
BUILD_DIR_DEBUG=$(BUILD_DIR)/debug
BUILD_DIR_TEST=$(BUILD_DIR)/test
BUILD_DIR_TOOLS=$(BUILD_DIR)/tools
TEST_FILTER ?=
GENERATED_SRC_DIR=generated-src
FONT_SOURCE=$(GENERATED_SRC_DIR)/fonts.h
.DEFAULT_GOAL := all

.PHONY: test_deps 3rdparty

# Use GCC
export CC=gcc
export CXX=g++

ignore_3rdparty:
	mkdir -p $(3RDPARTY_DIR)
	echo "Checks: '-*'" > $(3RDPARTY_DIR)/.clang-tidy

ignore_build:
	mkdir -p $(3RDPARTY_DIR)
	mkdir -p $(BUILD_DIR)
	echo "Checks: '-*'" > $(BUILD_DIR)/.clang-tidy

test_deps:
	cd $(3RDPARTY_DIR) && \
	wget https://github.com/google/googletest/releases/download/v1.16.0/googletest-1.16.0.tar.gz && \
	tar -xf googletest-1.16.0.tar.gz && \
	mv googletest-1.16.0 googletest

3rdparty: ignore_build
	cd $(3RDPARTY_DIR) && \
	wget https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip && \
	rm -rf glfw-3.4 glfw && \
	unzip glfw-3.4.zip && \
	mv glfw-3.4 glfw
	
	cd $(3RDPARTY_DIR) && \
	wget https://github.com/Dav1dde/glad/archive/refs/tags/v2.0.8.zip && \
	rm -rf glad-2.0.8 glad && \
	unzip v2.0.8.zip && \
	mv glad-2.0.8 glad
	
	cd $(3RDPARTY_DIR) && \
	wget https://github.com/ocornut/imgui/archive/refs/tags/v1.93.0.tar.gz && \
	rm -rf imgui-1.93.0 imgui && \
	tar -xvf v1.93.0.tar.gz && \
	mv imgui-1.93.0 imgui

	cd $(3RDPARTY_DIR) && \
	wget https://github.com/marzer/tomlplusplus/archive/c38c9b922a68fc9772b25d7f606133d3ec4decfd.zip && \
	rm -rf tomlplusplus-c38c9b922a68fc9772b25d7f606133d3ec4decfd tomlplusplus && \
	unzip c38c9b922a68fc9772b25d7f606133d3ec4decfd.zip && \
	mv tomlplusplus-c38c9b922a68fc9772b25d7f606133d3ec4decfd tomlplusplus

configure_cli: fonts
	cmake -G "Ninja" -S. -B$(BUILD_DIR_RELEASE)
	# Copy compile commands db to root for lsp
	cp $(BUILD_DIR_RELEASE)/compile_commands.json .

configure_cli_debug: fonts
	cmake -G "Ninja" -S. -B$(BUILD_DIR_DEBUG) -DDEBUG=ON
	# Copy compile commands db to root for lsp
	cp $(BUILD_DIR_DEBUG)/compile_commands.json .

configure_debug: fonts
	cmake -G "Ninja" -S. -B$(BUILD_DIR_DEBUG) -DDEBUG=ON -DGUI=ON
	# Copy compile commands db to root for lsp
	cp $(BUILD_DIR_DEBUG)/compile_commands.json .

configure_release: fonts
	cmake -G "Ninja" -S. -B$(BUILD_DIR_RELEASE) -DGUI=ON
	# Copy compile commands db to root for lsp
	cp $(BUILD_DIR_RELEASE)/compile_commands.json .

configure_test:
	cmake -G "Ninja" -S. -B$(BUILD_DIR_TEST) -DDEBUG=ON -DUNIT_TESTING=ON
	# Copy compile commands db to root for lsp
	cp $(BUILD_DIR_TEST)/compile_commands.json .

configure_tools:
	cmake -G "Ninja" -S. -B$(BUILD_DIR_TOOLS)
	# Copy compile commands db to root for lsp
	cp $(BUILD_DIR_TOOLS)/compile_commands.json .

cli_debug: configure_cli_debug ignore_build
	cmake --build $(BUILD_DIR_DEBUG)

cli_release: configure_cli ignore_build
	cmake --build $(BUILD_DIR_RELEASE)

tools: configure_tools ignore_build
	cmake --build $(BUILD_DIR_TOOLS) --target t6framedump t6inputdump

$(GENERATED_SRC_DIR):
	mkdir -p $(GENERATED_SRC_DIR)

$(FONT_SOURCE): $(GENERATED_SRC_DIR)
	xxd -i fonts/DejaVuSansMono.ttf > $(FONT_SOURCE)

fonts: $(FONT_SOURCE)

debug: configure_debug ignore_build
	cmake --build $(BUILD_DIR_DEBUG)

release: configure_release ignore_build
	cmake --build $(BUILD_DIR_RELEASE)

test: configure_test ignore_build
	cmake --build $(BUILD_DIR_TEST)

run_test: test
	ctest --output-on-failure --test-dir $(BUILD_DIR_TEST) $(if $(strip $(TEST_FILTER)),-R "$(TEST_FILTER)")

# First-party translation units only. -quiet hides the summary of warnings
# suppressed in third-party and system headers. The header filter keeps
# warnings in src/ and test/ headers.
lint:
	run-clang-tidy -j 8 -quiet -allow-no-checks \
		-header-filter '$(CURDIR)/(src|test)/' \
		'$(CURDIR)/src/' '$(CURDIR)/test/'

format:
	find src -iname '*.h' -o -iname '*.cpp' -o -iname '*.hpp' | clang-format --style=file --files=/dev/stdin

check-format:
	find src -iname '*.h' -o -iname '*.cpp' -o -iname '*.hpp' | clang-format --style=file -n --Werror --files=/dev/stdin

check: check-format lint

clean_generated:
	rm -rf $(GENERATED_SRC_DIR)

clean: clean_generated
	rm -rf $(BUILD_DIR)

clean_3rdparty:
	rm -rf $(3RDPARTY_DIR)

clean_all: clean clean_3rdparty

all: test debug release cli_debug cli_release tools

rat: release check cli_release check test run_test
	cp $(BUILD_DIR_RELEASE)/compile_commands.json .
