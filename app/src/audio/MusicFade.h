#pragma once

#include <algorithm>

// Eases the music down under a jingle and back up after it, and out before another track takes over
class MusicFade
{
public:
    // Keeps the music quiet for this long; a shorter one never cuts a longer one off
    void duck(float seconds) { mSeconds = std::max(mSeconds, seconds); }

    // Fades out until the new track starts
    void leaveTrack() { mLeaving = true; }
    void startTrack()
    {
        mLeaving = false;
        mTrackLevel = 1.0f;
    }
    bool isTrackOver() const { return mLeaving && mTrackLevel <= 0.0f; }

    void update(float dt, float quietLevel)
    {
        mTrackLevel = mLeaving ? std::max(mTrackLevel - dt * OUT_SPEED, 0.0f) : 1.0f;
        float target = mSeconds > 0.0f ? quietLevel : 1.0f;
        mSeconds = std::max(mSeconds - dt, 0.0f);
        if (mLevel > target)
        {
            mLevel = std::max(mLevel - dt * DOWN_SPEED, target);
        }
        else
        {
            mLevel = std::min(mLevel + dt * UP_SPEED, target);
        }
    }

    float getLevel() const { return mLevel * mTrackLevel; }

private:
    static constexpr float DOWN_SPEED = 5.0f; // Per second
    static constexpr float UP_SPEED = 0.8f;
    static constexpr float OUT_SPEED = 1.0f;

    float mSeconds = 0.0f;
    float mLevel = 1.0f;
    float mTrackLevel = 1.0f;
    bool mLeaving = false;
};
