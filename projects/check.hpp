// A very small test helper shared by all four projects.
#pragma once
#include <iostream>
#include <string>

inline int failures = 0;

inline void check(bool passed, const std::string& what) {
    std::cout << (passed ? "ok    " : "FAIL  ") << what << "\n";
    if (!passed) ++failures;
}

template <class Error, class Action>
void checkThrows(Action action, const std::string& what) {
    bool threw = false;
    try {
        action();
    } catch (const Error&) {
        threw = true;
    }
    check(threw, what);
}

inline int report() {
    std::cout << (failures ? "Some tests failed.\n" : "All tests passed.\n");
    return failures ? 1 : 0;
}
