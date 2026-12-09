#include "FighterPose.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "Fighter.h"

namespace
{
    const float kPi = 3.14159265f;

    // 1 at the start, dying away over about `frames`
    float fade(int frame, float frames)
    {
        return std::exp(-(float)frame / frames);
    }

    float smooth(float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    void attackPose(const Fighter& fighter, const MoveData& move, FighterPose& pose)
    {
        int frame = fighter.getMoveFrame();
        float weight = std::clamp((float)move.damage / 60.0f, 0.6f, 1.6f); // Heavier hits swing harder
        float windup = 0.0f;
        float strike = 0.0f;
        if (frame <= move.startup)
        {
            windup = smooth((float)frame / (float)std::max(1, move.startup));
        }
        else if (frame <= move.lastActive())
        {
            strike = 1.0f;
        }
        else
        {
            strike = 1.0f - smooth((float)(frame - move.lastActive()) / (float)(move.recovery + 1));
        }

        // A shell attack throws its weight in; a kick tips the shell back as the foot shoots out
        float lean = move.foot ? -8.0f : 10.0f;
        pose.tilt = -5.0f * weight * windup + lean * weight * strike;
        pose.scaleX = 1.0f - 0.06f * windup + 0.1f * weight * strike;
        pose.scaleY = 1.0f + 0.05f * windup - 0.06f * weight * strike;
        pose.offsetX = -1.5f * windup + 3.0f * weight * strike;
        if (move.foot)
        {
            pose.footOut = true;
            pose.foot = strike;
        }
        if (fighter.getStance() == Stance::Crouching)
        {
            pose.tilt += 4.0f * strike;
        }
        if (fighter.isAirborne())
        {
            pose.tilt += 6.0f * strike; // Diving at them
        }

        if (move.kind == MoveKind::Throw)
        {
            pose.tilt = -4.0f * windup + 14.0f * strike;
        }
        if (move.launch.frame > 0 && frame >= move.launch.frame - 2)
        {
            pose.scaleY = 1.0f + 0.25f * strike; // Shooting upward
            pose.scaleX = 1.0f - 0.12f * strike;
            pose.tilt = 4.0f * strike;
        }
        if (move.pull.frames.covers(frame))
        {
            pose.tilt = -12.0f; // Hauling on the thread
        }
        if (move.projectile.spawnFrame > 0)
        {
            int fromSpawn = std::abs(frame - move.projectile.spawnFrame);
            if (fromSpawn < 6)
            {
                float puff = 0.15f * (1.0f - (float)fromSpawn / 6.0f); // Puffing out the cloud
                pose.scaleX += puff;
                pose.scaleY += puff;
            }
        }
        if (move.kind == MoveKind::Super && frame <= move.startup)
        {
            float pulse = 0.05f * std::sin((float)frame * 0.8f);
            pose.scaleX += pulse;
            pose.scaleY += pulse;
        }
        if (move.name.find("roll") != std::string::npos)
        {
            pose.spin = 360.0f * smooth((float)frame / (float)std::max(1, move.lastActive())); // One full roll forward
            pose.tilt = 0.0f;
        }
        if (move.name.find("spiral") != std::string::npos && strike > 0.0f)
        {
            pose.scaleX *= std::max(0.25f, std::fabs(std::cos((float)frame * 0.6f))); // Turning round and round
        }
    }
}

FighterPose poseFor(const Fighter& fighter)
{
    FighterPose pose;
    int frame = fighter.getStateFrame();
    float forward = fighter.getVelX() * (float)fighter.getFacing();
    const CharacterData& data = fighter.getData();
    switch (fighter.getState())
    {
    case FighterState::Idle:
    {
        float breath = std::sin((float)frame * 0.07f);
        pose.scaleY = 1.0f + 0.025f * breath;
        pose.scaleX = 1.0f - 0.02f * breath;
        pose.footOut = true;
        break;
    }
    case FighterState::Walk:
    {
        // A waddle: rocking from side to side with a little hop on each step, leaning the way it goes
        float cycle = (float)frame * 0.32f;
        pose.tilt = (forward >= 0.0f ? 4.0f : -3.0f) + std::sin(cycle) * 5.0f;
        pose.offsetY = std::fabs(std::sin(cycle)) * 2.0f;
        pose.scaleY = 1.0f - 0.03f * std::fabs(std::cos(cycle));
        pose.footOut = true;
        pose.foot = std::sin(cycle);
        break;
    }
    case FighterState::Crouch:
    {
        float settle = fade(frame, 3.0f);
        pose.scaleX = 1.0f + 0.1f * settle;
        pose.scaleY = 1.0f - 0.1f * settle;
        pose.tilt = 2.0f;
        break;
    }
    case FighterState::PreJump:
    {
        float squat = smooth((float)frame / (float)std::max(1, data.prejump));
        pose.scaleY = 1.0f - 0.18f * squat;
        pose.scaleX = 1.0f + 0.14f * squat;
        break;
    }
    case FighterState::Air:
    {
        float rise = std::clamp(fighter.getVelY() / 7.0f, -1.0f, 1.0f);
        pose.scaleY = 1.0f + 0.12f * rise;
        pose.scaleX = 1.0f - 0.08f * rise;
        pose.tilt = std::clamp(forward * 3.0f, -10.0f, 10.0f);
        break;
    }
    case FighterState::Landing:
    {
        float squash = fade(frame, 2.5f);
        pose.scaleY = 1.0f - 0.16f * squash;
        pose.scaleX = 1.0f + 0.12f * squash;
        break;
    }
    case FighterState::Dash:
        pose.tilt = forward >= 0.0f ? 12.0f : -10.0f;
        pose.scaleX = 1.1f;
        pose.scaleY = 0.93f;
        break;
    case FighterState::Attack:
        if (const MoveData* pMove = fighter.getCurrentMove())
        {
            attackPose(fighter, *pMove, pose);
        }
        break;
    case FighterState::Hitstun:
    {
        float recoil = fade(frame, 7.0f);
        pose.tilt = -16.0f * recoil;
        pose.scaleX = 1.0f - 0.12f * recoil;
        pose.scaleY = 1.0f + 0.06f * recoil;
        pose.offsetX = -2.0f * recoil;
        pose.eyesShut = frame < 10;
        break;
    }
    case FighterState::Blockstun:
    {
        float brace = fade(frame, 5.0f);
        pose.tilt = -6.0f * brace;
        pose.scaleX = 1.0f - 0.08f * brace;
        break;
    }
    case FighterState::AirHit:
        pose.lying = smooth((float)frame / 6.0f);
        pose.eyesShut = true;
        break;
    case FighterState::Knockdown:
        pose.lying = 1.0f;
        pose.offsetY = frame < 10 ? 5.0f * std::sin(kPi * (float)frame / 10.0f) : 0.0f; // Bouncing off the sand
        pose.eyesShut = true;
        break;
    case FighterState::GetUp:
    {
        float up = smooth((float)frame / (float)std::max(1, data.getupFrames));
        pose.lying = 1.0f - up;
        pose.scaleY = 1.0f + 0.08f * std::sin(kPi * up);
        break;
    }
    case FighterState::Grabbing:
        pose.tilt = 10.0f;
        pose.scaleX = 1.06f;
        break;
    case FighterState::Grabbed:
        pose.tilt = -12.0f + std::sin((float)frame * 1.3f) * 3.0f; // Struggling
        pose.scaleX = 0.9f;
        pose.eyesShut = true;
        break;
    case FighterState::Dazed:
        pose.lying = 1.0f;
        pose.tilt = std::sin((float)frame * 0.12f) * 8.0f; // Rocking on its back
        pose.eyesShut = true;
        break;
    case FighterState::KO:
        pose.lying = 1.0f;
        pose.eyesShut = true;
        break;
    }
    return pose;
}
