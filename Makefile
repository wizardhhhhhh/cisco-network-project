CXX = g++
CXXFLAGS = -Wall -Wextra -std=c++17 -pthread
LIBS = -lncurses -lrt

all: arbiter/arbiter hip/hip asp/asp
	@echo Build complete.

arbiter/arbiter: arbiter/arbiter.cpp
	$(CXX) $(CXXFLAGS) arbiter/*.cpp -o arbiter/arbiter $(LIBS)

hip/hip: hip/hip.cpp
	$(CXX) $(CXXFLAGS) hip/*.cpp -o hip/hip $(LIBS)

asp/asp: asp/asp.cpp
	$(CXX) $(CXXFLAGS) asp/*.cpp -o asp/asp $(LIBS)

clean:
	rm -f arbiter/arbiter hip/hip asp/asp

.PHONY: all clean