CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic

helpdesk: main.cpp store.hpp
	$(CXX) $(CXXFLAGS) main.cpp -o $@ -lsqlite3

test: test.cpp ../check.hpp store.hpp
	$(CXX) $(CXXFLAGS) test.cpp -o run-tests -lsqlite3
	./run-tests

clean:
	rm -f helpdesk run-tests

.PHONY: test clean
