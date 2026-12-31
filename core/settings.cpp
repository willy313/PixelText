#include "settings.h"
#include <algorithm>

namespace pixeltext
{

AreaSettings withValidNumbers(AreaSettings s)
{
	constexpr int farthest = 1'000'000, largestArea = 30'000, longestScroll = 10'000, farthestShadow = 100, lightest = 0xFFFFFF;
	const auto keepBetween = [](int smallest, int& value, int largest) { value = std::clamp(value, smallest, largest); };
	const auto keepChoice = [](auto& choice, auto last) { choice = std::clamp(choice, decltype(last){}, last); };
	keepBetween(-farthest, s.x, farthest);
	keepBetween(-farthest, s.y, farthest);
	keepBetween(1, s.width, largestArea);
	keepBetween(1, s.height, largestArea);
	keepBetween(0, s.typingSpeed, farthest);
	keepBetween(0, s.pageScroll, longestScroll);
	keepBetween(-largestArea, s.symbolX, largestArea);
	keepBetween(-largestArea, s.symbolY, largestArea);
	keepBetween(smallestSize, s.textSize, largestSize);
	keepBetween(-largestArea, s.lineSpacing, largestArea);
	keepBetween(0, s.padding, largestArea);
	keepBetween(-farthestShadow, s.shadowX, farthestShadow);
	keepBetween(-farthestShadow, s.shadowY, farthestShadow);
	for (int* color : { &s.textColor, &s.outlineColor, &s.shadowColor })
		*color &= lightest;
	keepChoice(s.autoSize, AutoSize::Height);
	keepChoice(s.symbolPosition, SymbolPosition::AfterText);
	keepChoice(s.horizontal, Align::End);
	keepChoice(s.vertical, Align::End);
	return s;
}

}
