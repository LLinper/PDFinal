#include "TestRunner.h"

#include <cstdio>

namespace tests {
namespace {

int checkCount = 0;
int failureCount = 0;

}  // namespace

void Check(bool condition, const char* expression, const char* file, int line) {
    ++checkCount;
    if (!condition) {
        ++failureCount;
        std::printf("FAIL %s:%d  %s\n", file, line, expression);
    }
}

int RunTests(const TestCase* first, const TestCase* last) {
    checkCount = 0;
    failureCount = 0;
    int caseCount = 0;
    int placeholderCount = 0;

    for (const TestCase* test = first; test != last; ++test) {
        ++caseCount;
        const int checksBefore = checkCount;
        test->run();
        if (checkCount == checksBefore) {
            ++placeholderCount;
            std::printf("PLACEHOLDER %s\n", test->name);
        }
    }

    std::printf("Tests: %d run, %d placeholders, %d checks, %d failed checks\n",
                caseCount, placeholderCount, checkCount, failureCount);
    return failureCount;
}

}  // namespace tests
