#include "ArcadeRun.h"

namespace
{
    using Phase = StageDirector::Phase;
}

ArcadeRun::ArcadeRun(const std::vector<const CharacterData*>& players, const std::vector<StageData>& stages,
                     const std::map<std::string, const CharacterData*>& enemies, int firstStage, unsigned seed)
    : mDirector(players, stages, enemies, seed)
{
    mDirector.start(firstStage);
}

void ArcadeRun::tick(const std::vector<InputFrame>& inputs)
{
    ButtonMask pressed = 0;
    for (const InputFrame& input : inputs)
    {
        pressed |= input.pressed;
    }
    Phase phase = mDirector.getPhase();
    if (phase == Phase::Continue)
    {
        if ((pressed & ATTACKS) != 0)
        {
            mDirector.continueRun();
        }
        else if ((pressed & maskOf(Button::Throw)) != 0)
        {
            mDirector.giveUp();
        }
    }
    else if (phase == Phase::StageClear && mDirector.getPhaseFrames() >= StageDirector::TALLY_FRAMES && (pressed & ATTACKS) != 0)
    {
        mDirector.advance();
    }

    phase = mDirector.getPhase();
    bool inControl = phase == Phase::Fighting || phase == Phase::Moving || phase == Phase::Dueling || phase == Phase::BossFight;
    mDirector.tick(inControl ? inputs : std::vector<InputFrame>{});
}

bool ArcadeRun::isOver() const
{
    return mDirector.getPhase() == Phase::GameOver || mDirector.getPhase() == Phase::Complete;
}

bool ArcadeRun::isFrozen() const
{
    Phase phase = mDirector.getPhase();
    bool inControl = phase == Phase::Fighting || phase == Phase::Moving || phase == Phase::Dueling || phase == Phase::BossFight;
    const Arena& arena = mDirector.getEncounter().getArena();
    return !inControl || arena.getHitstop() > 0 || arena.getSuperFreeze() > 0;
}

std::uint32_t ArcadeRun::checksum() const
{
    state::Hasher hasher;
    const_cast<StageDirector&>(mDirector).visitState(hasher); // The hasher only reads
    return hasher.get();
}

std::vector<std::uint8_t> ArcadeRun::saveState() const
{
    state::Writer writer;
    const_cast<StageDirector&>(mDirector).visitState(writer); // The writer only reads
    return std::move(writer.bytes());
}

bool ArcadeRun::loadState(const std::vector<std::uint8_t>& bytes)
{
    StageDirector copy = mDirector;
    state::Reader reader(bytes.data(), bytes.size());
    copy.visitState(reader);
    if (!reader.ok())
    {
        return false;
    }
    mDirector = copy;
    return true;
}
