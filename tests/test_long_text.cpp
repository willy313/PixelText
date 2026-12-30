// The stress test of the specification: very long texts in every setting.
#include "helpers.h"
#include <chrono>

static std::string longText(int kind, int length)
{
	static const std::string english = "The [color=#FF8800]old[/color] bridge is broken. You will need a [wave=4,25]boat[/wave] to cross it. ";
	static const std::string japanese = "「橋が壊れています。」川を渡るには、舟が必要です。";
	static const std::string word = "incomprehensibility";
	const std::string& part = kind == 0 ? english : kind == 1 ? japanese : word;
	const int partLength = static_cast<int>(parseTags(part).characters.size());
	std::string result;
	for (int i = 0; i < length; i += partLength)
		result += part;
	return result;
}

static double milliseconds(const std::function<void()>& work)
{
	const auto start = std::chrono::steady_clock::now();
	work();
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

// Every character that is not a space or a line break must be on a page, in the right order
static bool nothingIsLost(const Playback& state)
{
	std::size_t next = 0;
	const auto& letters = state.layout().letters;
	for (std::size_t i = 0; i < state.text().characters.size(); ++i)
	{
		if (next < letters.size() && letters[next].character == static_cast<int>(i))
			++next;
		else if (!isSpace(state.text().characters[i].code) && state.text().characters[i].code != U'\n')
			return false;
	}
	return next == letters.size();
}

TEST("Very long texts, typed and all at once, in every setting")
{
	for (int kind = 0; kind < 3; ++kind)
	{
		const std::string shorter = longText(kind, 10'000), longer = longText(kind, 100'000);
		for (AutoSize autoSize : { AutoSize::Off, AutoSize::Width, AutoSize::Height })
			for (bool typed : { true, false })
			{
				Stage stage([&](AreaSettings& s) { s.autoSize = autoSize; s.typingSpeed = typed ? 100 : 0; s.width = 300; s.height = 90; });
				const double shortTime = milliseconds([&] { stage.area.setText(shorter); });
				CHECK(nothingIsLost(stage.area.state()));
				const double longTime = milliseconds([&] { stage.area.setText(longer); });
				CHECK(nothingIsLost(stage.area.state()));
				CHECK(longTime < 40 * shortTime + 5);
				if (typed)
					std::cout << "    " << (kind == 0 ? "English" : kind == 1 ? "Japanese" : "one word") << ", setting " << static_cast<int>(autoSize)
						<< ": " << shortTime << " ms for 10,000 and " << longTime << " ms for 100,000 characters\n";
			}
	}
}

TEST("Typing stays fast near the end of a very long text")
{
	for (AutoSize autoSize : { AutoSize::Off, AutoSize::Width, AutoSize::Height })
	{
		Stage stage([&](AreaSettings& s) { s.autoSize = autoSize; s.width = 300; s.height = 90; s.typingSpeed = 1; });
		stage.area.setText(longText(0, 100'000));
		while (stage.area.state().shown() < 99'000)
		{
			stage.frames(1);
			if (stage.area.isWaiting())
				stage.area.continueText();
		}
		stage.change([](AreaSettings& s) { s.typingSpeed = 100; });
		Image screen(640, 480);
		constexpr int count = 100;
		const double time = milliseconds([&]
		{
			for (int i = 0; i < count; ++i)
			{
				stage.frames(1);
				const Rect r = stage.area.area();
				std::fill(screen.pixels.begin(), screen.pixels.end(), 0);
				stage.area.draw(screen, std::max(r.left, r.right - screen.width), std::max(r.top, r.bottom - screen.height));
			}
		});
		std::cout << "    setting " << static_cast<int>(autoSize) << ": " << time / count << " ms per frame\n";
		CHECK(time / count < 16);
	}
}

TEST("Setting the same long text in every frame costs almost nothing")
{
	Stage stage;
	const std::string text = longText(1, 100'000);
	stage.area.setText(text);
	const double time = milliseconds([&]
	{
		for (int i = 0; i < 100; ++i)
			stage.area.setText(text);
	});
	CHECK(time / 100 < 1);
}

TEST("Setting long texts many times does not collect memory")
{
	Stage stage([](AreaSettings& s) { s.typingSpeed = 0; });
	const std::string texts[] = { longText(0, 10'000), longText(1, 10'000) };
	for (int i = 0; i < 200; ++i)
		stage.area.setText(texts[i % 2]);
	CHECK(stage.area.state().layout().letters.capacity() < 40'000);
	CHECK(stage.list.takeEvents().size() <= 200);
}
