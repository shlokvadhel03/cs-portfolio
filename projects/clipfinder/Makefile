CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic

clipfinder: main.cpp clips.hpp
	$(CXX) $(CXXFLAGS) main.cpp -o $@

test: test.cpp ../check.hpp clips.hpp
	$(CXX) $(CXXFLAGS) test.cpp -o run-tests
	./run-tests

clean:
	rm -f clipfinder run-tests

.PHONY: test clean
