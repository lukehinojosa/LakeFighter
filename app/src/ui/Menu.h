#pragma once

#include <functional>
#include <string>
#include <vector>

#include "../input/MenuInput.h"

// A vertical list of choices moved through with up and down. Actions run on confirm, toggles flip, and choices
// cycle with left and right. Drawing is separate (MenuView), so this stays testable.
class Menu
{
public:
    enum class Kind
    {
        Action,
        Toggle,
        Choice
    };

    struct Item
    {
        Kind kind = Kind::Action;
        std::string label;
        std::function<void()> onSelect;
        bool* pToggle = nullptr;
        int* pChoice = nullptr;
        std::vector<std::string> options;
    };

    enum class Result
    {
        None,
        Back
    };

    // What the player just did, for a sound
    enum class Feedback
    {
        None,
        Moved,
        Chose
    };

    void clear();
    void addAction(std::string label, std::function<void()> onSelect);
    void addToggle(std::string label, bool* pValue);
    void addChoice(std::string label, std::vector<std::string> options, int* pIndex);

    // Moves, changes values and runs actions; Back means the player asked to leave this menu
    Result update(const MenuInput& input);

    // Confirms the item at this index, as a click on it would
    void activate(int index);

    void select(int index);

    // The last thing done since this was asked
    Feedback takeFeedback();

    int getSelected() const { return mSelected; }
    int size() const { return (int)mItems.size(); }
    const Item& getItem(int index) const { return mItems[index]; }

    // "ON", "OFF" or the chosen option; empty for actions
    std::string valueText(int index) const;

private:
    void step(int index, int direction);

    std::vector<Item> mItems;
    int mSelected = 0;
    Feedback mFeedback = Feedback::None;
};
