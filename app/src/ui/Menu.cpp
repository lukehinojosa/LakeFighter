#include "Menu.h"

#include <utility>

void Menu::clear()
{
    mItems.clear();
    mSelected = 0;
}

void Menu::addAction(std::string label, std::function<void()> onSelect)
{
    Item item;
    item.kind = Kind::Action;
    item.label = std::move(label);
    item.onSelect = std::move(onSelect);
    mItems.push_back(std::move(item));
}

void Menu::addToggle(std::string label, bool* pValue)
{
    Item item;
    item.kind = Kind::Toggle;
    item.label = std::move(label);
    item.pToggle = pValue;
    mItems.push_back(std::move(item));
}

void Menu::addChoice(std::string label, std::vector<std::string> options, int* pIndex)
{
    Item item;
    item.kind = Kind::Choice;
    item.label = std::move(label);
    item.options = std::move(options);
    item.pChoice = pIndex;
    mItems.push_back(std::move(item));
}

Menu::Result Menu::update(const MenuInput& input)
{
    if (input.back)
    {
        return Result::Back;
    }
    if (mItems.empty())
    {
        return Result::None;
    }
    int count = size();
    if (input.up)
    {
        select((mSelected + count - 1) % count);
    }
    if (input.down)
    {
        select((mSelected + 1) % count);
    }
    if (input.left)
    {
        step(mSelected, -1);
    }
    if (input.right)
    {
        step(mSelected, 1);
    }
    if (input.confirm)
    {
        activate(mSelected);
    }
    return Result::None;
}

void Menu::activate(int index)
{
    if (index < 0 || index >= size())
    {
        return;
    }
    mSelected = index;
    mFeedback = Feedback::Chose;
    Item& item = mItems[index];
    if (item.kind == Kind::Action)
    {
        // A copy, since an action may rebuild this menu and destroy the original
        std::function<void()> action = item.onSelect;
        if (action)
        {
            action();
        }
        return;
    }
    step(index, 1);
}

void Menu::step(int index, int direction)
{
    Item& item = mItems[index];
    if (item.kind == Kind::Toggle && item.pToggle != nullptr)
    {
        mFeedback = Feedback::Chose;
        *item.pToggle = !*item.pToggle;
    }
    else if (item.kind == Kind::Choice && item.pChoice != nullptr && !item.options.empty())
    {
        mFeedback = Feedback::Chose;
        int count = (int)item.options.size();
        *item.pChoice = ((*item.pChoice + direction) % count + count) % count;
    }
}

void Menu::select(int index)
{
    if (index >= 0 && index < size())
    {
        if (index != mSelected && mFeedback == Feedback::None)
        {
            mFeedback = Feedback::Moved;
        }
        mSelected = index;
    }
}

Menu::Feedback Menu::takeFeedback()
{
    return std::exchange(mFeedback, Feedback::None);
}

std::string Menu::valueText(int index) const
{
    const Item& item = mItems[index];
    if (item.kind == Kind::Toggle && item.pToggle != nullptr)
    {
        return *item.pToggle ? "ON" : "OFF";
    }
    if (item.kind == Kind::Choice && item.pChoice != nullptr && *item.pChoice >= 0 && *item.pChoice < (int)item.options.size())
    {
        return item.options[*item.pChoice];
    }
    return "";
}
