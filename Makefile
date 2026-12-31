# Builds and runs the tests on Linux or a Mac:
#   make -j test        all tests
#   make -j test-safe   the same, but also finds memory and arithmetic errors (slower)
#   make preview        a program that draws a text into a picture, see tools/preview.cpp
#   make windows        the windows of the editor as a program for Windows, see tools/windows.cpp (needs MinGW)
CXXFLAGS = -std=c++17 -Wall -Wextra -Werror $(gcc_only) $(mode)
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
build/fast/%: mode := -O2
build/safe/%: mode := -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all
build/%/run:
	$(CXX) $(CXXFLAGS) $^ -o $@

# Two warnings of g++ that are wrong here: DarkEdif gives a constant the name of its own type, and some versions of g++
# see a dangling pointer in every string that is moved
gcc_only := $(shell $(CXX) --version | grep -q -i clang || echo -Wno-changes-meaning -Wno-dangling-pointer)

build/fast/run: $(sources:%.cpp=build/fast/%.o)
build/safe/run: $(sources:%.cpp=build/safe/%.o)

preview: build/preview
build/preview: build/fast/tools/preview.o $(core:%.cpp=build/fast/%.o)
	$(CXX) $(CXXFLAGS) $^ -o $@

windows: build/windows.exe
build/windows.exe: tools/windows.cpp $(filter-out %/Platform.cpp,$(wildcard extension/windows/*.cpp)) \
		extension/AreaFields.cpp extension/KitEditing.cpp extension/Preview.cpp $(core)
	@mkdir -p $(@D)
	x86_64-w64-mingw32-g++ -std=c++17 -Wall -Wextra -O1 -static -I. $^ -o $@ -lcomctl32 -lcomdlg32 -lgdi32 -lole32 -lwindowscodecs -luuid

define compile
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(if $(findstring fusion/,$<)$(findstring extension/,$<),-I. -Itests/fusion) -MMD -MP -c $< -o $@
endef
build/fast/%.o: %.cpp
	$(compile)
build/safe/%.o: %.cpp
	$(compile)
-include $(sources:%.cpp=build/fast/%.d) $(sources:%.cpp=build/safe/%.d)

.PHONY: test test-safe preview windows
.SECONDARY:
