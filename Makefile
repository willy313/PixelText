# Builds and runs the tests of the core on Linux or a Mac:
#   make -j test        all tests
#   make -j test-safe   the same, but also finds memory and arithmetic errors (slower)
#   make preview        a program that draws a text into a picture, see tools/preview.cpp
CXXFLAGS := -std=c++20 -Wall -Wextra -Werror
sources := $(wildcard core/*.cpp) $(wildcard tests/*.cpp)

test: build/fast/run
	$<
test-safe: safe-part-0 safe-part-1 safe-part-2 safe-part-3
safe-part-%: build/safe/run
	$< $* 4
build/fast/%: CXXFLAGS += -O2
build/safe/%: CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all

build/%/run:
	$(CXX) $(CXXFLAGS) $^ -o $@
build/fast/run: $(sources:%.cpp=build/fast/%.o)
build/safe/run: $(sources:%.cpp=build/safe/%.o)

preview: build/preview
build/preview: build/fast/tools/preview.o $(filter build/fast/core/%,$(sources:%.cpp=build/fast/%.o))
	$(CXX) $(CXXFLAGS) $^ -o $@

build/fast/%.o build/safe/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -c $< -o $@
-include $(sources:%.cpp=build/fast/%.d) $(sources:%.cpp=build/safe/%.d)

.PHONY: test test-safe preview
.SECONDARY:
