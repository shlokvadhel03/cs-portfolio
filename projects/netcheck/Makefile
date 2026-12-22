CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic

netcheck: main.cpp checks.hpp
	$(CXX) $(CXXFLAGS) main.cpp -o $@

test: test.cpp ../check.hpp checks.hpp
	$(CXX) $(CXXFLAGS) test.cpp -o run-tests
	./run-tests

clean:
	rm -f netcheck run-tests

.PHONY: test clean
