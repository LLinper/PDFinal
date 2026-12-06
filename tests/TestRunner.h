#pragma once

namespace tests {

using TestFunction = void (*)();

struct TestCase {
    const char* name;
    TestFunction run;
};

void Check(bool condition, const char* expression, const char* file, int line);
int RunTests(const TestCase* first, const TestCase* last);

}  // namespace tests

#define CHECK(condition) \
    ::tests::Check(static_cast<bool>(condition), #condition, __FILE__, __LINE__)
