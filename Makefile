CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
CPPFLAGS += -Iinclude

SRCS = src/main.cpp src/hash_map.cpp src/file_utils.cpp \
       src/duplicate_finder.cpp src/brute_force.cpp
OBJS = $(SRCS:src/%.cpp=build/%.o)

build/dupfinder: $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: src/%.cpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

build:
	mkdir -p build

clean:
	rm -rf build

.PHONY: clean
