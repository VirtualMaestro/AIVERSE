// An exception that escapes the API under test is a finding: print its type and message, then crash
// so libFuzzer saves the input (on Windows a plain std::terminate exits without an artifact).
#pragma once
#include <cstdio>
#include <exception>
#include <typeinfo>

template <class F> int fuzzGuard(F&& body) {
    try { body(); }
    catch (const std::exception& e) { std::fprintf(stderr, "UNCAUGHT %s: %s\n", typeid(e).name(), e.what()); std::fflush(stderr); __builtin_trap(); }
    catch (...) { std::fprintf(stderr, "UNCAUGHT non-std exception\n"); std::fflush(stderr); __builtin_trap(); }
    return 0;
}
