#include "Researcher.h"

#include <algorithm>

#include "TransectBoss.h"

namespace
{
    const int kOuchFrames = 24;

    bool isResting(HandState state)
    {
        return state == HandState::Withdrawn || state == HandState::SwipeWindup || isRugglesState(state);
    }

    bool isBusy(HandState state)
    {
        return state != HandState::Hover && state != HandState::Rising && !isResting(state);
    }

    bool isLiningUp(HandState state)
    {
        return state == HandState::SmackAim || state == HandState::GrabLower || state == HandState::GrabSweep;
    }
}

bool isRugglesState(HandState state)
{
    return state == HandState::SwipeAcross || state == HandState::SwipePause || state == HandState::SwipeLeave;
}

ResearcherPose researcherPoseFor(const TransectBoss& boss)
{
    ResearcherPose pose;
    pose.x = boss.getResearcherX();
    pose.distance = boss.getResearcherDistance();
    pose.facingAway = boss.isResearcherLeaving();
    pose.look = std::clamp((boss.getPlayerX() - pose.x) / 140.0f, -1.0f, 1.0f);

    bool ouch = false;
    bool liningUp = false;
    float lean = 0.0f;
    for (int index = 0; index < TransectBoss::HAND_COUNT; ++index)
    {
        const BossHand& hand = boss.getHand(index);
        ouch = ouch || hand.state == HandState::Staggered || hand.sinceHit < kOuchFrames;
        liningUp = liningUp || isLiningUp(hand.state);
        if (isBusy(hand.state))
        {
            lean += (float)hand.side;
        }
        if (isResting(hand.state))
        {
            (hand.side < 0 ? pose.leftArmResting : pose.rightArmResting) = true;
        }
        if (hand.state == HandState::SwipeWindup || isRugglesState(hand.state))
        {
            // Off screen he looks toward the barking, then follows Ruggles across
            pose.watchingRuggles = true;
            pose.look = std::clamp((hand.x - pose.x) / 50.0f, -1.0f, 1.0f);
        }
    }
    pose.lean = std::clamp(lean, -1.0f, 1.0f);

    if (boss.isDefeated())
    {
        pose.face = ResearcherFace::Dizzy;
    }
    else if (ouch)
    {
        pose.face = ResearcherFace::Ouch;
    }
    else if (boss.getHoldingHand() >= 0)
    {
        pose.face = ResearcherFace::Delighted;
    }
    else if (liningUp)
    {
        pose.face = ResearcherFace::Focused;
    }
    return pose;
}
