#include "Dance.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace
{
    const float kPi = 3.14159265f;
    const int kBeatsPerBar = 4;
    const int kBeatsPerMove = 16;
    const float kDanceEnergy = 0.5f; // Quieter than this, they only sway

    struct Section
    {
        int bar;
        float energy;
    };

    // The song's parts, as they are laid out in tools/make_music.py
    const Section kSections[] = { { 0, 0.15f },  { 4, 0.35f },  { 8, 0.6f },  { 12, 0.9f }, { 20, 1.0f }, { 28, 1.0f }, { 36, 0.2f },
                                  { 40, 0.35f }, { 44, 0.6f }, { 48, 0.9f }, { 56, 1.0f }, { 64, 1.0f }, { 72, 0.3f } };

    float smooth(float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    // Up and back down once over a beat
    float hop(float t)
    {
        return 4.0f * t * (1.0f - t);
    }

    double wrap(double value, double size)
    {
        double left = std::fmod(value, size);
        return left < 0.0 ? left + size : left;
    }

    DancePose sway(double beat, int dancer)
    {
        DancePose pose;
        float swing = std::sin((float)wrap(beat / 4.0, 1.0) * 2.0f * kPi + (float)dancer * 0.35f);
        pose.x = swing * 3.0f;
        pose.lean = swing * 9.0f;
        pose.leftArm = 0.55f - swing * 0.35f;
        pose.rightArm = 0.55f + swing * 0.35f;
        pose.lift = std::fabs(swing) * 1.5f;
        return pose;
    }

    DancePose bounce(double beat, float t)
    {
        DancePose pose;
        bool odd = wrap(beat, 2.0) >= 1.0;
        pose.lift = hop(t) * 14.0f;
        pose.lean = (odd ? 8.0f : -8.0f) * hop(t);
        pose.leftArm = pose.rightArm = hop(t);
        return pose;
    }

    DancePose sideStep(double beat, float t)
    {
        const float spots[] = { 0.0f, 12.0f, 0.0f, -12.0f };
        int step = (int)wrap(beat, 4.0);
        DancePose pose;
        float from = spots[step];
        float to = spots[(step + 1) % 4];
        pose.x = from + (to - from) * smooth(t);
        pose.lift = hop(t) * 5.0f;
        pose.lean = (to > from ? 10.0f : -10.0f) * hop(t);
        pose.leftArm = to > from ? 0.1f : hop(t);
        pose.rightArm = to > from ? hop(t) : 0.1f;
        return pose;
    }

    DancePose spin(double beat, float t)
    {
        DancePose pose;
        if (wrap(beat, 4.0) < 2.0)
        {
            pose.turn = std::cos((float)wrap(beat, 4.0) * kPi);
            pose.lift = hop((float)wrap(beat, 4.0) / 2.0f) * 16.0f;
            pose.leftArm = pose.rightArm = 0.5f;
            return pose;
        }
        pose.lift = hop(t) * 4.0f;
        pose.leftArm = pose.rightArm = 1.0f - hop(t) * 0.3f;
        return pose;
    }

    DancePose wave(double beat, float t, int dancer)
    {
        DancePose pose;
        float turn = (float)wrap(beat - dancer * 0.5, 8.0);
        bool jumping = turn < 2.0f;
        pose.lift = jumping ? hop(turn / 2.0f) * 26.0f : hop(t) * 2.0f;
        pose.leftArm = pose.rightArm = jumping ? hop(turn / 2.0f) : 0.15f;
        return pose;
    }

    DancePose clap(double beat, float t)
    {
        DancePose pose;
        bool clapping = wrap(beat, 2.0) >= 1.0;
        pose.lift = clapping ? hop(t) * 9.0f : 0.0f;
        pose.leftArm = pose.rightArm = clapping ? 1.0f : 0.35f + 0.65f * t * t;
        pose.lean = wrap(beat, 4.0) >= 2.0 ? 6.0f : -6.0f;
        return pose;
    }
}

double VictorySong::beatAt(double seconds)
{
    return seconds * BEATS_PER_SECOND;
}

float VictorySong::energyAt(double seconds)
{
    double bar = wrap(beatAt(seconds) / kBeatsPerBar, BARS);
    int section = 0;
    for (int index = 0; index < (int)std::size(kSections); ++index)
    {
        if (bar >= kSections[index].bar)
        {
            section = index;
        }
    }
    int before = (section + (int)std::size(kSections) - 1) % (int)std::size(kSections);
    float blend = smooth((float)(bar - kSections[section].bar));
    return kSections[before].energy + (kSections[section].energy - kSections[before].energy) * blend;
}

DancePose danceAt(double beat, int dancer, float energy)
{
    float t = (float)wrap(beat, 1.0);
    DancePose pose;
    if (energy < kDanceEnergy)
    {
        pose = sway(beat, dancer);
    }
    else
    {
        switch ((int)wrap(std::floor(beat / kBeatsPerMove), 5.0))
        {
        case 0:
            pose = bounce(beat, t);
            break;
        case 1:
            pose = sideStep(beat, t);
            break;
        case 2:
            pose = wave(beat, t, dancer);
            break;
        case 3:
            pose = clap(beat, t);
            break;
        default:
            pose = spin(beat, t);
            break;
        }
        // They squash as they land on each beat, then spring back
        pose.stretch = 1.0f + 0.1f * hop(t) - 0.16f * energy * std::exp(-t * 9.0f);
        pose.lift *= energy;
    }
    pose.mouth = std::exp(-t * 3.0f) * energy;
    return pose;
}
