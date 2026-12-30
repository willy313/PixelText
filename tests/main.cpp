// Runs all tests, or one part of them: "run 0 3" runs the first of three parts, so that parts can run side by side.
#include "check.h"
#include <cstdlib>

int main(int count, char** arguments)
{
	const std::size_t part = count > 2 ? std::strtoul(arguments[1], nullptr, 10) : 0;
	const std::size_t parts = count > 2 ? std::strtoul(arguments[2], nullptr, 10) : 1;
	std::size_t testsRun = 0;
	for (std::size_t i = part; i < allTests().size(); i += parts, ++testsRun)
	{
		const int before = failures;
		allTests()[i].run();
		if (failures > before)
			std::cout << "FAILED: " << allTests()[i].name << "\n\n";
	}
	std::cout << testsRun << " tests, " << failures << " failed checks\n";
	return failures == 0 ? 0 : 1;
}
