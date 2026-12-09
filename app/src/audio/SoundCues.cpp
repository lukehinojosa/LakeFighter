#include "SoundCues.h"

#include <algorithm>
#include <utility>

namespace
{
    using Phase = StageDirector::Phase;

    const int kMediumDamage = 45; // Attacks doing at least this much sound medium
    const int kHeavyDamage = 85;
    const int kTallyLineFrames = 10; // The tally adds a line this often
    const int kTallyLines = 8;

    std::string byStrength(const std::string& name, int damage)
    {
        if (damage >= kHeavyDamage)
        {
            return name + "_heavy";
        }
        return name + (damage >= kMediumDamage ? "_medium" : "_light");
    }

    std::string phaseSound(Phase phase)
    {
        switch (phase)
        {
        case Phase::Intro:
            return "stage_start";
        case Phase::Moving:
            return "go";
        case Phase::RoundIntro:
            return "round_start";
        case Phase::Dueling:
        case Phase::BossFight:
            return "fight";
        case Phase::BossDown:
            return "ko";
        case Phase::StageClear:
            return "stage_clear";
        case Phase::GameOver:
            return "game_over";
        case Phase::Complete:
            return "victory";
        default:
            return "";
        }
    }
}

MusicMood musicMoodFor(const StageDirector& director)
{
    Phase phase = director.getPhase();
    if (phase == Phase::GameOver)
    {
        return MusicMood::Background;
    }
    if (director.isBossStage())
    {
        bool beaten = phase == Phase::BossDown || phase == Phase::StageClear || phase == Phase::Complete;
        return beaten ? MusicMood::Ending : MusicMood::Battle;
    }
    return director.isInDuel() ? MusicMood::Battle : MusicMood::Background;
}

void SoundCues::reset()
{
    *this = SoundCues{};
}

void SoundCues::add(const std::string& name)
{
    if (!name.empty() && std::find(mNames.begin(), mNames.end(), name) == mNames.end())
    {
        mNames.push_back(name);
    }
}

std::vector<std::string> SoundCues::take()
{
    return std::exchange(mNames, {});
}

void SoundCues::watch(Arena& arena)
{
    for (const Arena::ContactEvent& contact : arena.takeContacts())
    {
        switch (contact.kind)
        {
        case Arena::ContactEvent::Kind::Hit:
            add(byStrength("hit", contact.damage));
            break;
        case Arena::ContactEvent::Kind::Block:
        case Arena::ContactEvent::Kind::Clash:
            add("block");
            break;
        case Arena::ContactEvent::Kind::ThrowTech:
            add("throw_tech");
            break;
        }
    }
    mFighters.resize(std::max((int)mFighters.size(), arena.getSlotCount()));
    for (int slot = 0; slot < (int)mFighters.size(); ++slot)
    {
        watchFighter(arena, slot);
    }
}

void SoundCues::watchFighter(const Arena& arena, int slot)
{
    SeenFighter before = mFighters[slot];
    SeenFighter& seen = mFighters[slot];
    seen = SeenFighter{};
    if (!arena.isActive(slot))
    {
        return;
    }
    const Fighter& fighter = arena.getFighter(slot);
    seen.active = true;
    seen.state = fighter.getState();
    seen.pMove = fighter.getCurrentMove();
    seen.moveFrame = seen.pMove != nullptr ? fighter.getMoveFrame() : 0;
    seen.defeated = fighter.isDefeated();
    seen.fullMeter = fighter.getMeter() >= Fighter::METER_MAX;
    if (!before.active)
    {
        return;
    }

    bool onPlayerTeam = arena.getTeam(slot) == 0;
    if (seen.pMove != nullptr && (seen.pMove != before.pMove || seen.moveFrame < before.moveFrame))
    {
        add(seen.pMove->sound.empty() ? byStrength("whoosh", seen.pMove->damage) : seen.pMove->sound);
    }
    if (seen.defeated && !before.defeated)
    {
        add(onPlayerTeam ? "ko" : "enemy_down");
    }
    if (onPlayerTeam && seen.fullMeter && !before.fullMeter)
    {
        add("meter_full");
    }
    if (seen.state == before.state)
    {
        return;
    }
    switch (seen.state)
    {
    case FighterState::Air:
        if (before.state == FighterState::PreJump)
        {
            add("jump");
        }
        break;
    case FighterState::Landing:
        add("land");
        break;
    case FighterState::Dash:
        add("dash");
        break;
    case FighterState::Knockdown:
    case FighterState::Dazed:
    case FighterState::KO:
        if (before.state == FighterState::AirHit)
        {
            add("knockdown");
        }
        break;
    case FighterState::Grabbed:
        add("grab");
        break;
    default:
        break;
    }
}

void SoundCues::watch(Encounter& encounter)
{
    watch(encounter.getArena());
    if (encounter.getCollectEvents() > mCollects)
    {
        add("collect");
    }
    if (encounter.getReattaches() > mReattaches)
    {
        add("reattach");
    }
    mCollects = encounter.getCollectEvents();
    mReattaches = encounter.getReattaches();
}

void SoundCues::watch(StageDirector& director)
{
    watch(director.getEncounter());
    if (director.isBossStage())
    {
        watchBoss(director.getBoss());
    }
    else
    {
        mBoss = SeenBoss{};
    }
    watchPhase(director);
}

void SoundCues::watchBoss(const TransectBoss& boss)
{
    SeenBoss before = mBoss;
    mBoss.active = true;
    mBoss.phase = boss.getPhase();
    mBoss.escape = boss.getHoldingHand() >= 0 ? boss.getEscapeProgress() : 0.0f;
    mBoss.quadrat = boss.getQuadrat().state;
    mBoss.clipboardLanded = boss.getClipboard().landed;
    for (int index = 0; index < TransectBoss::HAND_COUNT; ++index)
    {
        mBoss.hands[index] = boss.getHand(index).state;
    }
    if (!before.active)
    {
        return;
    }

    for (int index = 0; index < TransectBoss::HAND_COUNT; ++index)
    {
        HandState was = before.hands[index];
        HandState now = mBoss.hands[index];
        if (now == was)
        {
            continue;
        }
        if (was == HandState::Holding && now == HandState::Open)
        {
            add("bag_escape");
        }
        if (was == HandState::Holding && now == HandState::Rising)
        {
            add("boss_slam"); // Slammed down, bag and all
        }
        switch (now)
        {
        case HandState::SmackFlat:
            add("boss_slam");
            break;
        case HandState::GrabSweep:
        case HandState::SwipeAcross:
            add("boss_swipe");
            break;
        case HandState::SwipeWindup:
            add("boss_ripple");
            break;
        case HandState::Holding:
            add("bag");
            break;
        case HandState::Staggered:
            add("boss_stagger");
            break;
        default:
            break;
        }
    }
    if (mBoss.phase > before.phase)
    {
        add("boss_rumble");
    }
    if (mBoss.escape > before.escape)
    {
        add("bag_rustle");
    }
    if (mBoss.quadrat == QuadratState::Down && before.quadrat != QuadratState::Down)
    {
        add("quadrat");
    }
    if (mBoss.clipboardLanded && !before.clipboardLanded)
    {
        add("clipboard");
    }
}

void SoundCues::watchPhase(const StageDirector& director)
{
    Phase phase = director.getPhase();
    bool changed = !mSeenPhase || phase != mPhase;
    // The boss stage's music makes its own entrances
    bool hasJingle = !director.isBossStage() || (phase != Phase::Intro && phase != Phase::StageClear && phase != Phase::Complete);
    if (changed && hasJingle)
    {
        add(phaseSound(phase));
    }
    if (phase == Phase::Continue)
    {
        int seconds = director.getContinueSeconds();
        if (changed || seconds != mContinueSeconds)
        {
            add("continue_tick");
        }
        mContinueSeconds = seconds;
    }
    if (phase == Phase::StageClear)
    {
        int frame = director.getPhaseFrames();
        if (frame > 0 && frame % kTallyLineFrames == 0 && frame <= kTallyLineFrames * kTallyLines)
        {
            add("tally_tick");
        }
    }
    if (changed && phase == Phase::RoundOver && director.getRoundResult() == StageDirector::RoundResult::PlayerWon)
    {
        add("ko");
    }
    mPhase = phase;
    mSeenPhase = true;
}
