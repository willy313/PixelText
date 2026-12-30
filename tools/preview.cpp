// Draws a text area into a picture without Fusion, to look at while working on the core:
//   make preview && build/preview "Hello [wave=4,25]there[/wave]!" picture.bmp [font.pixelfont] [zoom]
#include "../core/area_list.h"
#include "../core/bytes.h"
#include <fstream>
#include <iostream>
#include <iterator>

using namespace pixeltext;

static std::string bitmapFile(const Image& image, int zoom)
{
	const int width = image.width * zoom, height = image.height * zoom;
	ByteWriter file;
	file.bytes("BM");
	for (int value : { 54 + width * height * 4, 0, 54, 40, width, -height, 1 | 32 << 16, 0, 0, 0, 0, 0, 0 })
		file.number(static_cast<std::int32_t>(value));
	constexpr std::uint32_t background = 0x304060;
	for (int y = 0; y < height; ++y)
		for (int x = 0; x < width; ++x)
		{
			const std::uint32_t pixel = image.pixels[static_cast<std::size_t>(y / zoom) * image.width + x / zoom];
			std::uint32_t mixed = 0;
			for (int shift = 0; shift < 24; shift += 8)
				mixed |= ((pixel >> shift & 255) + scale(background >> shift & 255, 255 - (pixel >> 24))) << shift;
			file.number(mixed);
		}
	return file.data;
}

int main(int count, char** arguments)
{
	if (count < 3)
	{
		std::cout << "preview <text> <picture.bmp> [font.pixelfont] [zoom]\n";
		return 1;
	}
	Project project;
	AreaSettings& settings = project.areas.front();
	settings.width = 240;
	settings.height = 80;
	settings.padding = 4;
	settings.letterByLetter = false;
	settings.outline = true;
	settings.shadowX = settings.shadowY = 1;
	settings.waitingSymbol = "▼";
	if (count > 3)
	{
		std::ifstream input(arguments[3], std::ios::binary);
		std::string error;
		const auto font = Font::read({ std::istreambuf_iterator<char>(input), {} }, error);
		if (!font)
		{
			std::cout << error << "\n";
			return 1;
		}
		settings.font = settings.rubyFont = font->name;
		project.fonts.add(font);
	}
	AreaList list(std::move(project));
	TextArea& area = *list.all().front();
	area.setText(arguments[1]);
	for (const std::string& warning : list.takeWarnings())
		std::cout << warning << "\n";
	const Rect r = area.drawnArea();
	Image image(r.width(), r.height());
	area.draw(image, r.left, r.top);
	std::ofstream(arguments[2], std::ios::binary) << bitmapFile(image, count > 4 ? std::stoi(arguments[4]) : 1);
}
