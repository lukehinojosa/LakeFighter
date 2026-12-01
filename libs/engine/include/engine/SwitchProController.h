#pragma once

#include <future>
#include <memory>

namespace engine
{
    // What a Switch Pro controller is doing, by Nintendo's button names
    struct SwitchProState
    {
        bool a = false;
        bool b = false;
        bool x = false;
        bool y = false;
        bool l = false;
        bool r = false;
        bool zl = false;
        bool zr = false;
        bool minus = false;
        bool plus = false;
        bool home = false;
        bool capture = false;
        bool leftStick = false;
        bool rightStick = false;
        bool up = false;
        bool down = false;
        bool left = false;
        bool right = false;
        float leftX = 0.0f; // Sticks run from -1 to 1, with up as +y the way the controller reports it
        float leftY = 0.0f;
        float rightX = 0.0f;
        float rightY = 0.0f;
    };

    // Reads Nintendo Switch Pro controllers, and controllers imitating one, straight from the device. Windows' own
    // controller input often gets nothing from them, because they wait to be told how to report. Windows only.
    class SwitchProController
    {
    public:
        SwitchProController();
        ~SwitchProController();

        // Reads every report waiting from an open controller. While none is open and a Nintendo controller is connected,
        // looks for one now and then on another thread, since searching takes long enough to drop frames.
        void update(double now, bool nintendoConnected);

        bool isOpen() const;

        // Reporting recently, so its state can be trusted over raylib's
        bool isLive(double now) const;

        const SwitchProState& getState() const { return mState; }

        // Reports read since it was opened, to tell a live connection from a silent one
        int getReportCount() const { return mReports; }

        // The latest report's ID and its first button bytes as sent, for checking the decoding
        unsigned char getReportId() const { return mReportId; }
        const unsigned char* getButtonBytes() const { return mButtonBytes; }

    private:
        struct Device;

        static std::unique_ptr<Device> search(double now);
        void close();
        void parse(const unsigned char* pData, unsigned long length, double now);

        std::unique_ptr<Device> mpDevice;
        std::future<std::unique_ptr<Device>> mSearch;
        SwitchProState mState;
        double mNextSearch = 0.0;
        double mLastReport = -1.0;
        int mReports = 0;
        unsigned char mReportId = 0;
        unsigned char mButtonBytes[3] = {};
    };
}
