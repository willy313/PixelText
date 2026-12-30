// Reading and writing little-endian data, used by font files and by the data saved in a Fusion object.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

namespace pixeltext
{

class ByteWriter
{
public:
	template <class Number>
	void number(Number value)
	{
		const auto bits = static_cast<std::make_unsigned_t<Number>>(value);
		for (std::size_t i = 0; i < sizeof(Number); ++i)
			data.push_back(static_cast<char>((bits >> (8 * i)) & 0xFF));
	}
	void bytes(std::string_view value) { data.append(value); }

	std::string data;
};

// Reading past the end gives zeros and turns ok() off, so a damaged file can be read first and checked once.
class ByteReader
{
public:
	explicit ByteReader(std::string_view source) : data(source) {}

	template <class Number>
	Number number()
	{
		const std::string_view source = bytes(sizeof(Number));
		std::make_unsigned_t<Number> bits = 0;
		for (std::size_t i = 0; i < source.size(); ++i)
			bits |= static_cast<std::make_unsigned_t<Number>>(static_cast<std::uint64_t>(static_cast<unsigned char>(source[i])) << (8 * i));
		return static_cast<Number>(bits);
	}
	std::string_view bytes(std::size_t count)
	{
		if (count > left())
		{
			good = false;
			position = data.size();
			return {};
		}
		position += count;
		return data.substr(position - count, count);
	}

	bool ok() const { return good; }
	std::size_t at() const { return position; }
	std::size_t left() const { return data.size() - position; }

private:
	std::string_view data;
	std::size_t position = 0;
	bool good = true;
};

}
