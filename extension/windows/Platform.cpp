// The Windows version of Platform.hpp: Fusion's runtime structures, its graphics surfaces (cSurface), and files.
#ifdef _WIN32
#include "Common.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <map>

#ifndef FUSION_INTERNAL_ACCESS
#error Define FUSION_INTERNAL_ACCESS for the whole project (ci/assemble.ps1 does)
#endif

using namespace pixeltext;

namespace platform
{

// ---- The game window and the object ----

Rect window(RunHeader* game)
{
	const int left = game->get_WindowX(), top = game->get_WindowY();
	return { left, top, left + std::max(1, static_cast<int>(game->rh3.rh3WindowSx)), top + std::max(1, static_cast<int>(game->rh3.rh3WindowSy)) };
}

// Asked from Windows, because Fusion's own numbers are not documented. A game window can be stretched on the screen.
Point mouse(RunHeader* game)
{
	const Rect visible = window(game);
	POINT place;
	RECT client;
	if (!GetCursorPos(&place) || !ScreenToClient(game->rhHEditWin, &place) || !GetClientRect(game->rhHEditWin, &client)
		|| client.right <= 0 || client.bottom <= 0)
		return { visible.left - 1, visible.top - 1 };
	const auto inGame = [](int pixel, int gameSize, int windowSize) { return static_cast<int>(floorDivide(static_cast<std::int64_t>(pixel) * gameSize, windowSize)); };
	return { visible.left + inGame(place.x, visible.width(), client.right), visible.top + inGame(place.y, visible.height(), client.bottom) };
}

int framesPerSecond(RunHeader* game) { return static_cast<int>(game->get_App()->hdr.gaFrameRate); }

bool followsFrame(RunObjectMultiPlatPtr object)
{
	return (object->get_rHo()->hoOEFlags & OEFLAGS::SCROLLING_INDEPENDENT) == OEFLAGS::NONE;
}

// An object's rectangle starts at its position minus its hot spot
void coverWindow(RunObjectMultiPlatPtr object, const Rect& window)
{
	auto* const place = object->get_rHo();
	const Point hotSpot{ place->get_X() - window.left, place->get_Y() - window.top };
	if (hotSpot.x == place->hoImgXSpot && hotSpot.y == place->hoImgYSpot && window.width() == place->hoImgWidth && window.height() == place->hoImgHeight)
		return;
	place->hoImgXSpot = hotSpot.x;
	place->hoImgYSpot = hotSpot.y;
	place->SetSize(window.width(), window.height());      // also tells Fusion that the rectangle has changed
}

bool pickOnly(Extension& extension, int objects, const std::function<bool(const Rect& object)>& wanted)
{
	const short list = static_cast<short>(objects);
	std::map<short, std::vector<RunObjectMultiPlatPtr>> kept;    // by type: a qualifier stands for objects of several types
	for (RunObjectMultiPlatPtr object : DarkEdif::ObjectIterator(extension.rhPtr, list, DarkEdif::Selection::Implicit))
	{
		auto* const place = object->get_rHo();
		const int left = place->get_X() - place->get_ImgXSpot(), top = place->get_Y() - place->get_ImgYSpot();
		if (wanted({ left, top, left + place->get_ImgWidth(), top + place->get_ImgHeight() }))
			kept[place->get_Oi()].push_back(object);
	}
	if (kept.empty())
		return false;
	extension.Runtime.ObjectSelection.SelectNone(list);
	for (auto& [type, picked] : kept)
		extension.Runtime.ObjectSelection.SelectObjects(type, picked.data(), picked.size());
	return true;
}

// ---- Files ----

static bool readWholeFile(const std::wstring& path, std::string& contents)
{
	std::ifstream file(path.c_str(), std::ios::binary | std::ios::ate);
	const std::streamoff size = file ? static_cast<std::streamoff>(file.tellg()) : -1;
	if (size < 0)
		return false;
	contents.resize(static_cast<std::size_t>(size));
	file.seekg(0);
	return size == 0 || static_cast<bool>(file.read(contents.data(), size));
}

// Fusion gives the path itself, or a temporary copy of a file in the Binary Data
static bool readThroughFusion(const std::wstring& path, std::string& contents)
{
	mv* const mV = Edif::SDK->mV;
	std::wstring found(MAX_PATH + 1, L'\0');
	if (path.size() > MAX_PATH || !mV->mvGetFileW(path.c_str(), found.data(), 0))
		return false;
	found.resize(std::wcslen(found.c_str()));
	const bool read = readWholeFile(found, contents);
	if (_wcsicmp(found.c_str(), path.c_str()) != 0 && GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
		mV->mvReleaseFileW(path.c_str());
	return read;
}

bool readFile(RunHeader* game, const std::string& path, std::string& contents)
{
	const auto afterFolder = [](const std::wstring& file) { return file.find_last_of(L"/\\") + 1; };   // 0 when there is no folder
	const std::wstring wide = DarkEdif::UTF8ToWide(path), fileName = wide.substr(afterFolder(wide));
	if (fileName.empty())
		return false;
	if (readThroughFusion(wide, contents) || readThroughFusion(fileName, contents))
		return true;

	// Next to the application: the .exe file, or the .mfa file while it is tested in the editor
	wchar_t program[MAX_PATH + 1] = {};
	GetModuleFileNameW(nullptr, program, MAX_PATH);
	const TCHAR* const project = game->get_App()->get_editorFileName();
	for (const std::wstring& file : { std::wstring(program), DarkEdif::UTF8ToWide(DarkEdif::TStringToUTF8(project ? project : _T(""))) })
		if (readWholeFile(file.substr(0, afterFolder(file)) + fileName, contents))
			return true;
	return false;
}

// ---- Drawing ----

// Fusion keeps the colors (blue, green, red) and the alpha of an image in two separate buffers. A negative pitch means that
// the rows are stored from the bottom up.
ScreenImage::ScreenImage(RunHeader* game, const Image& image)
{
	surface = std::make_unique<DarkEdif::Surface>(game, true, false, static_cast<std::size_t>(image.width), static_cast<std::size_t>(image.height), true);
	cSurface& target = *surface->surf;
	LPBYTE const colors = target.LockBuffer();
	if (!colors)
		return;
	const std::ptrdiff_t pitch = target.GetPitch();
	const int bytes = std::max(3, target.GetDepth() / 8);
	std::vector<std::uint32_t> straight(image.pixels.size());
	std::transform(image.pixels.begin(), image.pixels.end(), straight.begin(), straightAlpha);
	for (int y = 0; y < image.height; ++y)
		for (int x = 0; x < image.width; ++x)
			std::memcpy(colors + y * pitch + x * bytes, &straight[static_cast<std::size_t>(y) * image.width + x], 3);
	target.UnlockBuffer(colors);

	if (LPBYTE const alphas = target.LockAlpha())
	{
		const std::ptrdiff_t alphaPitch = target.GetAlphaPitch();
		for (int y = 0; y < image.height; ++y)
			for (int x = 0; x < image.width; ++x)
				alphas[y * alphaPitch + x] = static_cast<BYTE>(straight[static_cast<std::size_t>(y) * image.width + x] >> 24);
		target.UnlockAlpha();
	}
	surface->WasAltered();
}

void ScreenImage::draw(DarkEdif::Surface& target, int left, int top) const
{
	const Rect whole{ left, top, left + static_cast<int>(surface->GetWidth()), top + static_cast<int>(surface->GetHeight()) };
	const Rect shown = common(whole, { 0, 0, static_cast<int>(target.GetWidth()), static_cast<int>(target.GetHeight()) });
	if (shown.empty())
		return;
	const auto fusionRect = [](const Rect& r) { return DarkEdif::Rect(r.left, r.top, r.right, r.bottom); };
	surface->CopySection(fusionRect(moved(shown, -left, -top)), target, fusionRect(shown), true, DarkEdif::BlitOptions::None, BlitOperation::Copy, 0);
}

static bool hasEffect(RunObjectMultiPlatPtr object)
{
	const RunSprite* const sprite = object->get_ros();
	if (!sprite)
		return false;
	const BlitOperation effect = sprite->get_Effect();
	return (effect & BlitOperation::Mask) != BlitOperation::Copy || (effect & BlitOperation::RGBAFilter) != BlitOperation::None;
}

// A surface that can be drawn on by the graphics card. Null in display modes without Direct3D: effects do not work there.
static std::unique_ptr<DarkEdif::Surface> effectSurface(RunHeader* game, DarkEdif::Surface& frame)
{
	cSurface* prototype = nullptr;
	if (!frame.IsHWA() || !GetSurfacePrototype(&prototype, 32, static_cast<int>(SurfaceType::HWA_RenderTargetTexture), static_cast<int>(frame.GetDriver())) || !prototype)
		return nullptr;
	auto surface = std::make_unique<cSurface>();
	surface->Create(static_cast<int>(frame.GetWidth()), static_cast<int>(frame.GetHeight()), prototype);
	if (!surface->IsValid())
		return nullptr;
	auto result = std::make_unique<DarkEdif::Surface>(game, surface.release());
	result->ownsSurface = true;
	return result;
}

void Screen::show(RunHeader* game, RunObjectMultiPlatPtr object, const std::function<void(DarkEdif::Surface& target)>& draw)
{
	// Asked for each time, because Fusion makes a new surface when the frame starts again
	cSurface* const shown = WinGetSurface(static_cast<int>(reinterpret_cast<std::intptr_t>(game->rhIdEditWin)));
	if (!shown || !shown->IsValid())
		return;
	if (!frame || frame->surf != shown)
	{
		frame = std::make_unique<DarkEdif::Surface>(game, shown, true);
		effect.reset();
	}

	if (!hasEffect(object))
		effect.reset();
	else if (!effect || effect->GetWidth() != frame->GetWidth() || effect->GetHeight() != frame->GetHeight())
		effect = effectSurface(game, *frame);
	if (!effect)
	{
		draw(*frame);
		return;
	}

	// The effect is for the object as a whole, so all text areas are drawn into a surface of their own first
	effect->surf->BeginRendering(TRUE, 0);
	draw(*effect);
	effect->surf->EndRendering();
	const RunSprite* const sprite = object->get_ros();
	effect->CopyWithRotate(*frame, DarkEdif::PointF(0.0f, 0.0f), DarkEdif::Rect(0, 0, static_cast<int>(effect->GetWidth()), static_cast<int>(effect->GetHeight())),
		DarkEdif::Point(0, 0), 0.0f, DarkEdif::PointF(1.0f, 1.0f), true, sprite->get_Effect() & BlitOperation::EffectMask,
		static_cast<std::uint32_t>(sprite->get_EffectParam()), DarkEdif::BlitOptions::None);
}

// ---- Collisions ----

// Fusion's collision mask: a header of eleven numbers, then a bit for each pixel in rows of 16-bit words. All bits are 0 at first.
std::unique_ptr<DarkEdif::CollisionMask> emptyMask(int width, int height)
{
	constexpr int header = 44;
	const int bytesPerRow = (width + 15) / 16 * 2;
	auto mask = DarkEdif::CollisionMask::CreateWithSize(static_cast<std::size_t>(header) + static_cast<std::size_t>(bytesPerRow) * height + 2);
	if (mask)
	{
		const std::int32_t start[] = { header, width, height, bytesPerRow };
		std::memcpy(reinterpret_cast<std::uint8_t*>(mask->get_data()) - header, start, sizeof start);
	}
	return mask;
}

}
#endif
