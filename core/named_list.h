// Things with a name that a Pixel Text object holds: fonts, icons, the pictures of a controller.
#pragma once
#include "unicode.h"
#include <algorithm>
#include <memory>
#include <vector>

namespace pixeltext
{

template <class Item>
class NamedList
{
public:
	using Pointer = std::shared_ptr<const Item>;

	void add(Pointer item)                              // replaces the one with the same name
	{
		const auto existing = position(item->name);
		if (existing != items.end())
			*existing = std::move(item);
		else
			items.push_back(std::move(item));
	}
	void add(const NamedList& others)
	{
		for (const Pointer& item : others.items)
			add(item);
	}
	void remove(std::string_view name)
	{
		if (const auto found = position(name); found != items.end())
			items.erase(found);
	}
	Pointer find(std::string_view name) const           // null when there is none
	{
		const auto found = std::find_if(items.begin(), items.end(), [&](const Pointer& item) { return sameName(item->name, name); });
		return found == items.end() ? nullptr : *found;
	}
	const std::vector<Pointer>& all() const { return items; }

private:
	typename std::vector<Pointer>::iterator position(std::string_view name)
	{
		return std::find_if(items.begin(), items.end(), [&](const Pointer& item) { return sameName(item->name, name); });
	}

	std::vector<Pointer> items;
};

}
