#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "../stage/StageDirector.h"

// An arcade run played online by up to two players. The choices the local game makes in menus (continuing, giving
// up, skipping the tally) come from the players' inputs instead, so every machine makes them on the same frame.
class ArcadeRun
{
public:
    static constexpr ButtonMask ATTACKS = maskOf(Button::LS) | maskOf(Button::MS) | maskOf(Button::HS) | maskOf(Button::LF) |
                                          maskOf(Button::MF) | maskOf(Button::HF);

    // The data must outlive the run and every copy of it
    ArcadeRun(const std::vector<const CharacterData*>& players, const std::vector<StageData>& stages,
              const std::map<std::string, const CharacterData*>& enemies, int firstStage, unsigned seed);

    // One input for each player; an attack continues after a knockout or moves past the tally, throw gives up
    void tick(const std::vector<InputFrame>& inputs);

    const StageDirector& getDirector() const { return mDirector; }
    StageDirector& getDirectorForSounds() { return mDirector; } // Its cues take contacts, which no checksum covers

    bool isOver() const;
    bool isFrozen() const;
    std::uint32_t checksum() const;
    std::vector<std::uint8_t> saveState() const;
    bool loadState(const std::vector<std::uint8_t>& bytes);

private:
    StageDirector mDirector;
};
