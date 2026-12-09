#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "../input/InputTypes.h"

// What rollback needs from a game: copies to go back to, a step from everyone's inputs, and a checksum and
// snapshot so machines that drift apart can be put back in step
class RollbackGame
{
public:
    virtual ~RollbackGame() = default;

    virtual std::unique_ptr<RollbackGame> clone() const = 0;
    virtual void assign(const RollbackGame& other) = 0; // Becomes a copy of another of the same kind
    virtual void tick(const std::vector<InputFrame>& inputs) = 0;
    virtual std::uint32_t checksum() const = 0;
    virtual std::vector<std::uint8_t> saveState() const = 0;
    virtual bool loadState(const std::vector<std::uint8_t>& bytes) = 0;
    virtual bool isFrozen() const = 0; // A moment where a skipped or doubled step won't show
    virtual bool isOver() const = 0;
};

// Any game type with those as plain member functions
template<typename G>
class RollbackGameOf final : public RollbackGame
{
public:
    explicit RollbackGameOf(G game) : mGame(std::move(game)) {}

    G& get() { return mGame; }
    const G& get() const { return mGame; }

    std::unique_ptr<RollbackGame> clone() const override { return std::make_unique<RollbackGameOf<G>>(mGame); }
    void assign(const RollbackGame& other) override { mGame = static_cast<const RollbackGameOf<G>&>(other).mGame; }
    void tick(const std::vector<InputFrame>& inputs) override { mGame.tick(inputs); }
    std::uint32_t checksum() const override { return mGame.checksum(); }
    std::vector<std::uint8_t> saveState() const override { return mGame.saveState(); }
    bool loadState(const std::vector<std::uint8_t>& bytes) override { return mGame.loadState(bytes); }
    bool isFrozen() const override { return mGame.isFrozen(); }
    bool isOver() const override { return mGame.isOver(); }

private:
    G mGame;
};
