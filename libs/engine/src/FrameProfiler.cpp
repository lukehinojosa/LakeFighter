#include "engine/FrameProfiler.h"

#include <algorithm>
#include <cstring>

#include <raylib.h>

namespace engine
{
    namespace
    {
        const double kSummaryInterval = 10.0;
        const double kSlowFactor = 1.5;
    }

    void FrameProfiler::start(const std::string& path, double fixedHz)
    {
        stop();
        mLog.open(path, std::ios::trunc);
        if (!mLog.is_open())
        {
            return;
        }
        int refresh = GetMonitorRefreshRate(GetCurrentMonitor());
        mRefreshHz = refresh > 0 ? refresh : 60.0;
        mLog << "Frame profile\n"
             << "  monitor " << refresh << " Hz, window " << GetScreenWidth() << "x" << GetScreenHeight() << ", fixed steps at " << fixedHz
             << " Hz\n"
             << "  A frame is listed when it took over " << TextFormat("%.1f", expectedInterval() * kSlowFactor * 1000.0)
             << " ms. Times are in ms. 'present' includes waiting for vsync, so a big present with little else\n"
             << "  points at the driver or Windows; big numbers elsewhere point at the game.\n\n";
        mLog.flush();
        mLastEnd = -1.0;
        mSummaryStart = GetTime();
        mFrames = 0;
        mSlowFrames = 0;
        mIntervalSum = 0.0;
        mIntervalMax = 0.0;
        mStepCounts = {};
        mTotals.clear();
    }

    void FrameProfiler::stop()
    {
        if (mLog.is_open())
        {
            writeSummary(GetTime());
            mLog.close();
        }
    }

    double FrameProfiler::expectedInterval() const
    {
        return 1.0 / mRefreshHz;
    }

    void FrameProfiler::beginFrame()
    {
        double now = GetTime();
        mFrameStart = mLastEnd >= 0.0 ? mLastEnd : now;
        mLapStart = mFrameStart;
        mLapCount = 0;
        mNoteCount = 0;
        lap("between"); // Since the last frame ended: the window loop and this profiler's own log writes
    }

    void FrameProfiler::lap(const char* pName)
    {
        double now = GetTime();
        if (mLapCount < MAX_LAPS)
        {
            mLaps[mLapCount] = { pName, now - mLapStart };
            ++mLapCount;
        }
        mLapStart = now;
    }

    void FrameProfiler::note(const char* pName, double seconds)
    {
        if (mNoteCount < (int)mNotes.size())
        {
            mNotes[mNoteCount] = { pName, seconds };
            ++mNoteCount;
        }
    }

    void FrameProfiler::endFrame(int fixedSteps, const std::string& scene)
    {
        if (!mLog.is_open())
        {
            return;
        }
        bool wroteBefore = mWroteLastFrame;
        mWroteLastFrame = false;

        double tracked = 0.0;
        for (int index = 0; index < mLapCount; ++index)
        {
            tracked += mLaps[index].seconds;
            auto found = std::find_if(mTotals.begin(), mTotals.end(), [&](const Totals& totals) {
                return std::strcmp(totals.pName, mLaps[index].pName) == 0;
            });
            if (found == mTotals.end())
            {
                mTotals.push_back({ mLaps[index].pName, 0.0, 0.0 });
                found = mTotals.end() - 1;
            }
            found->sum += mLaps[index].seconds;
            found->max = std::max(found->max, mLaps[index].seconds);
        }

        double now = GetTime();
        double frameTime = now - mFrameStart;
        ++mFrames;
        mIntervalSum += frameTime;
        mIntervalMax = std::max(mIntervalMax, frameTime);
        ++mStepCounts[std::min(fixedSteps, 3)];

        if (frameTime > expectedInterval() * kSlowFactor)
        {
            ++mSlowFrames;
            mLog << TextFormat("%8.2fs  %-14s %6.1f  steps %d |", now, scene.c_str(), frameTime * 1000.0, fixedSteps);
            for (int index = 0; index < mLapCount; ++index)
            {
                mLog << TextFormat("  %s %.1f", mLaps[index].pName, mLaps[index].seconds * 1000.0);
            }
            mLog << TextFormat("  untracked %.1f", (frameTime - tracked) * 1000.0);
            for (int index = 0; index < mNoteCount; ++index)
            {
                mLog << TextFormat(" | %s %.1f", mNotes[index].pName, mNotes[index].seconds * 1000.0);
            }
            if (wroteBefore)
            {
                mLog << " | log written just before";
            }
            mLog << "\n";
            mWroteLastFrame = true;
        }

        if (now - mSummaryStart >= kSummaryInterval)
        {
            writeSummary(now);
            mWroteLastFrame = true;
        }
        if (mWroteLastFrame)
        {
            mLog.flush();
        }
        mLastEnd = GetTime();
    }

    void FrameProfiler::writeSummary(double now)
    {
        if (mFrames == 0)
        {
            return;
        }
        mLog << TextFormat("%8.2fs  -- %d frames, %.1f fps, average %.2f ms, worst %.1f ms, %d slow. Steps per frame 0:%d 1:%d 2:%d 3+:%d\n",
                           now, mFrames, mFrames / std::max(now - mSummaryStart, 0.001), mIntervalSum / mFrames * 1000.0, mIntervalMax * 1000.0,
                           mSlowFrames, mStepCounts[0], mStepCounts[1], mStepCounts[2], mStepCounts[3]);
        mLog << "           --";
        for (const Totals& totals : mTotals)
        {
            mLog << TextFormat("  %s avg %.2f max %.1f", totals.pName, totals.sum / mFrames * 1000.0, totals.max * 1000.0);
        }
        mLog << "\n";
        mSummaryStart = now;
        mFrames = 0;
        mSlowFrames = 0;
        mIntervalSum = 0.0;
        mIntervalMax = 0.0;
        mStepCounts = {};
        mTotals.clear();
    }
}
