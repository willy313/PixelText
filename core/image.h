// An image with see-through pixels, and the numbers, points and rectangles used around it.
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace pixeltext
{

// Divisions that round down or up, also for negative numbers
constexpr int floorDivide(std::int64_t value, int divisor)
{
	return static_cast<int>(value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor));
}
constexpr int ceilDivide(std::int64_t value, int divisor) { return -floorDivide(-value, divisor); }

struct Point
{
	int x = 0, y = 0;
};

struct Rect
{
	int left = 0, top = 0, right = 0, bottom = 0;

	int width() const { return right - left; }
	int height() const { return bottom - top; }
	bool empty() const { return right <= left || bottom <= top; }
	bool contains(int x, int y) const { return x >= left && x < right && y >= top && y < bottom; }
	bool operator==(const Rect& other) const
	{
		return left == other.left && top == other.top && right == other.right && bottom == other.bottom;
	}
	bool operator!=(const Rect& other) const { return !(*this == other); }
};

inline Rect moved(const Rect& r, int x, int y) { return { r.left + x, r.top + y, r.right + x, r.bottom + y }; }
inline Rect grown(const Rect& r, int by) { return { r.left - by, r.top - by, r.right + by, r.bottom + by }; }
inline Rect common(const Rect& a, const Rect& b)
{
	return { std::max(a.left, b.left), std::max(a.top, b.top), std::min(a.right, b.right), std::min(a.bottom, b.bottom) };
}
inline Rect around(const Rect& a, const Rect& b)
{
	return { std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right), std::max(a.bottom, b.bottom) };
}

// Multiplies two values from 0 to 255 that stand for 0 to 1
constexpr std::uint32_t scale(std::uint32_t a, std::uint32_t b) { return (a * b + 127) / 255; }

// One pixel (0xAARRGGBB, the color already multiplied by the alpha) with another one put over it
constexpr std::uint32_t over(std::uint32_t below, std::uint32_t above)
{
	const std::uint32_t left = 255 - (above >> 24);
	std::uint32_t result = 0;
	for (int shift = 0; shift < 32; shift += 8)
		result |= ((above >> shift & 255) + scale(below >> shift & 255, left)) << shift;
	return result;
}

struct Image
{
	int width = 0, height = 0;
	std::vector<std::uint32_t> pixels;   // 0xAARRGGBB, the color already multiplied by the alpha

	Image() = default;
	Image(int w, int h) : width(w), height(h), pixels(static_cast<std::size_t>(w) * h) {}

	std::uint32_t& at(int x, int y) { return pixels[static_cast<std::size_t>(y) * width + x]; }
	std::uint32_t at(int x, int y) const { return pixels[static_cast<std::size_t>(y) * width + x]; }

	// Puts a color (0xRRGGBB) over the pixel
	void blend(int x, int y, std::uint32_t color, std::uint32_t alpha)
	{
		std::uint32_t& pixel = at(x, y);
		const std::uint32_t source = alpha << 24 | scale(color >> 16 & 255, alpha) << 16 | scale(color >> 8 & 255, alpha) << 8 | scale(color & 255, alpha);
		pixel = alpha == 255 || pixel == 0 ? source : over(pixel, source);
	}
};

// The pixel as platforms want it: 0xAARRGGBB with the color not multiplied by the alpha
constexpr std::uint32_t straightAlpha(std::uint32_t pixel)
{
	const std::uint32_t alpha = pixel >> 24;
	if (alpha == 0 || alpha == 255)
		return pixel;
	std::uint32_t result = alpha << 24;
	for (int shift = 0; shift < 24; shift += 8)
		result |= std::min(255u, ((pixel >> shift & 255) * 255 + alpha / 2) / alpha) << shift;
	return result;
}

}
