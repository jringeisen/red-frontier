#pragma once
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
inline int gFailures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #c); gFailures++; } } while (0)
struct TestCase { const char* name; std::function<void()> fn; };
// Run all tests, or only those whose name contains argv[1].
inline int runTests(const std::vector<TestCase>& tests, int argc, char** argv) {
    int bad = 0, ran = 0;
    for (const auto& t : tests) {
        if (argc > 1 && (argv[1][0] == '=' ? std::strcmp(t.name, argv[1] + 1) != 0 : !std::strstr(t.name, argv[1]))) continue;
        const int before = gFailures;
        std::printf("%s\n", t.name); std::fflush(stdout);
        t.fn();
        ran++;
        if (gFailures != before) bad++;
    }
    std::printf("%d tests, %d failed\n", ran, bad);
    return bad || !ran ? 1 : 0;
}
