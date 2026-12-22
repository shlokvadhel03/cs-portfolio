CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic

buscheck: main.cpp transit.hpp
	$(CXX) $(CXXFLAGS) main.cpp -o $@

test: test.cpp ../check.hpp transit.hpp
	$(CXX) $(CXXFLAGS) test.cpp -o run-tests
	./run-tests

clean:
	rm -f buscheck run-tests

.PHONY: test clean
