# Builds and runs the tests on Linux or a Mac:
#   make -j test        all tests
#   make -j test-safe   the same, but also finds memory and arithmetic errors (slower)
#   make preview        a program that draws a text into a picture, see tools/preview.cpp
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror
core := $(wildcard core/*.cpp)
# Not extension/windows/, which needs Windows. tests/fusion/ has stand-ins for what it does.
extension := $(wildcard extension/*.cpp)
sources := $(core) $(extension) $(wildcard tests/*.cpp) $(wildcard tests/fusion/*.cpp)

test: build/fast/run
	$<
	python3 extension/menus.py --check
test-safe: safe-part-0 safe-part-1 safe-part-2 safe-part-3
safe-part-%: build/safe/run
	$< $* 4
build/fast/%: CXXFLAGS += -O2
build/safe/%: CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all
build/fast/extension/% build/safe/extension/% build/fast/tests/fusion/% build/safe/tests/fusion/%: CXXFLAGS += -I. -Itests/fusion $(allow_sdk_names)
# DarkEdif gives a constant the name of its own type, which only g++ minds
allow_sdk_names := $(shell $(CXX) --version | grep -q -i clang || echo -Wno-changes-meaning)

build/%/run:
	$(CXX) $(CXXFLAGS) $^ -o $@
build/fast/run: $(sources:%.cpp=build/fast/%.o)
build/safe/run: $(sources:%.cpp=build/safe/%.o)

preview: build/preview
build/preview: build/fast/tools/preview.o $(core:%.cpp=build/fast/%.o)
	$(CXX) $(CXXFLAGS) $^ -o $@

build/fast/%.o build/safe/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -c $< -o $@
-include $(sources:%.cpp=build/fast/%.d) $(sources:%.cpp=build/safe/%.d)

.PHONY: test test-safe preview
.SECONDARY:
