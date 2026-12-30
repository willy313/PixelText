// A very small test framework: TEST makes a test, CHECK and CHECK_EQUAL test something in it.
#pragma once
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

struct Test
{
	const char* name;
	std::function<void()> run;
};

inline std::vector<Test>& allTests()
{
	static std::vector<Test> tests;
	return tests;
}
inline int failures = 0;

struct AddTest
{
	AddTest(const char* name, std::function<void()> run) { allTests().push_back({ name, std::move(run) }); }
};

inline void fail(const char* file, int line, const std::string& message)
{
	++failures;
	std::cout << file << ":" << line << ": " << message << "\n";
}

template <class A, class B>
void checkEqual(const A& actual, const B& expected, const char* expression, const char* file, int line)
{
	if (actual == expected)
		return;
	std::ostringstream message;
	message << expression << "\n    is        " << actual << "\n    and not   " << expected;
	fail(file, line, message.str());
}

#define JOIN_NAMES(a, b) a##b
#define UNIQUE_NAME(a, b) JOIN_NAMES(a, b)
#define TEST(name) \
	static void UNIQUE_NAME(test, __LINE__)(); \
	static const AddTest UNIQUE_NAME(add, __LINE__)(name, UNIQUE_NAME(test, __LINE__)); \
	static void UNIQUE_NAME(test, __LINE__)()
#define CHECK(condition) ((condition) ? void() : fail(__FILE__, __LINE__, "not true: " #condition))
#define CHECK_EQUAL(actual, expected) checkEqual(actual, expected, #actual, __FILE__, __LINE__)
