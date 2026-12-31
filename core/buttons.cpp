#include "buttons.h"

namespace pixeltext
{

namespace
{

template <class Item>
auto position(const std::vector<Item>& items, std::string_view name)
{
	return std::find_if(items.begin(), items.end(), [&](const Item& item) { return sameName(item.name, name); });
}

template <class Item>
const Item* find(const std::vector<Item>& items, std::string_view name)
{
	const auto found = position(items, name);
	return found == items.end() ? nullptr : &*found;
}

template <class Item>
Item& findOrAdd(std::vector<Item>& items, std::string_view name)
{
	const auto index = position(items, name) - items.begin();
	if (index == static_cast<std::ptrdiff_t>(items.size()))
		items.push_back({ std::string(name), {} });
	return items[static_cast<std::size_t>(index)];
}

template <class Item>
void remove(std::vector<Item>& items, std::string_view name)
{
	if (const auto found = position(items, name); found != items.end())
		items.erase(found);
}

}

const Controller* ButtonTable::findController(std::string_view name) const { return find(controllers, name); }
const Button* ButtonTable::findButton(std::string_view name) const { return find(buttons, name); }

std::shared_ptr<const Picture> ButtonTable::picture(const Button& button, const Controller& on) const
{
	const auto chosen = button.pictures.find(on.name);
	return chosen == button.pictures.end() ? nullptr : on.pictures.find(chosen->second);
}

Controller& ButtonTable::addController(std::string_view name)
{
	if (controllers.empty())
		controller = name;
	return findOrAdd(controllers, name);
}

void ButtonTable::removeController(std::string_view name)
{
	const Controller* const removed = findController(name);
	if (!removed)
		return;
	for (Button& button : buttons)
		button.pictures.erase(removed->name);
	const bool wasShown = sameName(controller, name);
	remove(controllers, name);
	if (wasShown)
		controller = controllers.empty() ? std::string() : controllers.front().name;
}

Button& ButtonTable::addButton(std::string_view name) { return findOrAdd(buttons, name); }
void ButtonTable::removeButton(std::string_view name) { remove(buttons, name); }

void ButtonTable::add(const ButtonTable& others)
{
	const bool wasEmpty = controllers.empty();
	for (const Controller& other : others.controllers)
		addController(other.name).pictures.add(other.pictures);
	for (const Button& other : others.buttons)
	{
		Button& button = addButton(other.name);
		for (const auto& [on, picture] : other.pictures)
			if (const Controller* const known = findController(on))
				button.pictures[known->name] = picture;
	}
	if (wasEmpty)
		controller = others.controller;
}

}
