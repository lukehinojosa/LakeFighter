#pragma once

#include <array>
#include <fstream>
#include <string>
#include <vector>

namespace engine
{
    // Times each part of every frame and writes slow frames, with where their time went, to a log file
    class FrameProfiler
    {
    public:
        static constexpr int MAX_LAPS = 10;

        // Starts a log at this path, replacing any old one; nothing is recorded until this is called
        void start(const std::string& path, double fixedHz);
        void stop();
        bool isRunning() const { return mLog.is_open(); }

        void beginFrame();

        // Ends the current section, naming it; sections run back to back from beginFrame
        void lap(const char* pName);

        // A slice of an earlier section worth showing on its own, such as one system inside input
        void note(const char* pName, double seconds);

        void endFrame(int fixedSteps, const std::string& scene);

    private:
        struct Section
        {
            const char* pName = "";
            double seconds = 0.0;
        };

        struct Totals
        {
            const char* pName = "";
            double sum = 0.0;
            double max = 0.0;
        };

        void writeSummary(double now);
        double expectedInterval() const;

        std::ofstream mLog;
        double mFrameStart = 0.0;
        double mLastEnd = -1.0;
        double mLapStart = 0.0;
        std::array<Section, MAX_LAPS> mLaps{};
        int mLapCount = 0;
        std::array<Section, 4> mNotes{};
        int mNoteCount = 0;
        bool mWroteLastFrame = false;
        double mRefreshHz = 60.0;

        double mSummaryStart = 0.0;
        int mFrames = 0;
        int mSlowFrames = 0;
        double mIntervalSum = 0.0;
        double mIntervalMax = 0.0;
        std::array<int, 4> mStepCounts{};
        std::vector<Totals> mTotals;
    };
}
