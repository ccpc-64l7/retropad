CXX := g++
RC := windres
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -municode -DUNICODE -D_UNICODE -Iinclude
LDFLAGS := -mwindows
LDLIBS := -lcomdlg32 -lcomctl32 -lgdi32 -luser32 -lshell32 -lshlwapi

SRC := $(wildcard src/*.cpp)
OBJ := $(patsubst src/%.cpp,build/%.o,$(SRC))
RES := build/RetroPad.res

all: note++.exe

note++.exe: $(OBJ) $(RES)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/%.o: src/%.cpp | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(RES): res/RetroPad.rc res/resource.h res/RetroPad.ico | build
	$(RC) -Ires $< -O coff -o $@

build:
	mkdir -p build

clean:
	rm -rf build note++.exe

.PHONY: all clean
