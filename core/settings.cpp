#include "settings.h"
#include <algorithm>

namespace pixeltext
{

AreaSettings withValidNumbers(AreaSettings s, std::vector<std::string>* corrected)
{
	constexpr int farthest = 1'000'000, largestArea = 30'000, longestScroll = 10'000, farthestShadow = 100, lightest = 0xFFFFFF;
	const auto keepBetween = [&](auto smallest, auto& value, auto largest, const char* name)
	{
		const auto valid = std::clamp(value, smallest, largest);
		if (valid != value && corrected)
			corrected->push_back(std::string("The ") + name + " is out of range, so the nearest possible one is used");
		value = valid;
	};
	keepBetween(-farthest, s.x, farthest, "X position");
	keepBetween(-farthest, s.y, farthest, "Y position");
	keepBetween(1, s.width, largestArea, "width");
	keepBetween(1, s.height, largestArea, "height");
	keepBetween(0, s.typingSpeed, farthest, "typing speed");
	keepBetween(0, s.pageScroll, longestScroll, "page scroll");
	keepBetween(-largestArea, s.symbolX, largestArea, "X offset of the waiting symbol");
	keepBetween(-largestArea, s.symbolY, largestArea, "Y offset of the waiting symbol");
	keepBetween(smallestSize, s.textSize, largestSize, "text size");
	keepBetween(-largestArea, s.lineSpacing, largestArea, "line spacing");
	keepBetween(0, s.padding, largestArea, "padding");
	keepBetween(-farthestShadow, s.shadowX, farthestShadow, "X offset of the shadow");
	keepBetween(-farthestShadow, s.shadowY, farthestShadow, "Y offset of the shadow");
	for (int* color : { &s.textColor, &s.outlineColor, &s.shadowColor })
		*color &= lightest;
	keepBetween(AutoSize::Off, s.autoSize, AutoSize::Height, "auto size");
	keepBetween(SymbolPosition::BottomLeft, s.symbolPosition, SymbolPosition::AfterText, "position of the waiting symbol");
	keepBetween(Align::Start, s.horizontal, Align::End, "alignment");
	keepBetween(Align::Start, s.vertical, Align::End, "vertical alignment");
	return s;
}

}
