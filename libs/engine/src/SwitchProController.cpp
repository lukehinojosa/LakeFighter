#include "engine/SwitchProController.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <cwctype>
#include <string>
#include <vector>

// Kept apart from raylib, whose names clash with the Windows headers
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <hidsdi.h> // Brings in hidpi.h and hidusage.h with the types they need
#include <setupapi.h>
#endif

namespace engine
{
    namespace
    {
#ifdef _WIN32
        const unsigned short kNintendo = 0x057E;
        const unsigned short kProController = 0x2009;
        const double kSearchInterval = 2.0;
        const double kLiveWindow = 0.5;

        // Told from its path, since even opening some devices, such as headphones with volume buttons, can disturb them
        bool isProControllerPath(std::wstring path)
        {
            std::transform(path.begin(), path.end(), path.begin(), [](wchar_t c) { return (wchar_t)std::towlower(c); });
            return path.find(L"057e") != std::wstring::npos && path.find(L"2009") != std::wstring::npos;
        }
#endif

        // Sticks report 12 bits; 1600 either side of centre is about where a typical stick tops out
        float stickValue(int raw)
        {
            return std::clamp((float)(raw - 2048) / 1600.0f, -1.0f, 1.0f);
        }

        float wideStickValue(int raw)
        {
            return std::clamp((float)(raw - 32768) / 32768.0f, -1.0f, 1.0f);
        }
    }

#ifdef _WIN32
    struct SwitchProController::Device
    {
        HANDLE handle = INVALID_HANDLE_VALUE;
        HANDLE readEvent = nullptr;
        OVERLAPPED readOverlap{};
        bool reading = false;
        std::vector<unsigned char> input;
        size_t outputLength = 49;
        unsigned char counter = 0;
        double lastRequest = 0.0;

        ~Device()
        {
            if (handle != INVALID_HANDLE_VALUE)
            {
                CancelIo(handle);
                CloseHandle(handle);
            }
            if (readEvent != nullptr)
            {
                CloseHandle(readEvent);
            }
        }

        bool write(const unsigned char* pData, size_t size)
        {
            std::vector<unsigned char> report(std::max(outputLength, size), 0);
            std::memcpy(report.data(), pData, size);
            OVERLAPPED overlap{};
            overlap.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            DWORD written = 0;
            BOOL ok = WriteFile(handle, report.data(), (DWORD)report.size(), &written, &overlap);
            if (!ok && GetLastError() == ERROR_IO_PENDING)
            {
                if (WaitForSingleObject(overlap.hEvent, 30) == WAIT_OBJECT_0)
                {
                    ok = GetOverlappedResult(handle, &overlap, &written, FALSE);
                }
                else
                {
                    CancelIo(handle);
                    ok = FALSE;
                }
            }
            CloseHandle(overlap.hEvent);
            if (!ok)
            {
                ok = HidD_SetOutputReport(handle, report.data(), (ULONG)report.size());
            }
            return ok == TRUE;
        }

        // Subcommands ride on output report 1 with a packet counter and neutral rumble data
        void subcommand(unsigned char id, const unsigned char* pArgs, size_t count)
        {
            unsigned char data[64] = {};
            const unsigned char neutralRumble[8] = { 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40 };
            data[0] = 0x01;
            data[1] = (unsigned char)(counter++ & 0x0F);
            std::memcpy(data + 2, neutralRumble, sizeof(neutralRumble));
            data[10] = id;
            std::memcpy(data + 11, pArgs, count);
            write(data, 11 + count);
        }

        // Asks for full reports with buttons and sticks. Over USB a handshake comes first; Bluetooth ignores it.
        void requestFullReports(double now)
        {
            const unsigned char handshake[2] = { 0x80, 0x02 };
            write(handshake, sizeof(handshake));
            const unsigned char noTimeout[2] = { 0x80, 0x04 };
            write(noTimeout, sizeof(noTimeout));
            const unsigned char fullMode = 0x30;
            subcommand(0x03, &fullMode, 1);
            lastRequest = now;
        }
    };

    SwitchProController::SwitchProController() = default;

    SwitchProController::~SwitchProController() = default;

    bool SwitchProController::isOpen() const
    {
        return mpDevice != nullptr;
    }

    bool SwitchProController::isLive(double now) const
    {
        return mpDevice != nullptr && mLastReport >= 0.0 && now - mLastReport <= kLiveWindow;
    }

    std::unique_ptr<SwitchProController::Device> SwitchProController::search(double now)
    {
        GUID hidGuid;
        HidD_GetHidGuid(&hidGuid);
        HDEVINFO info = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (info == INVALID_HANDLE_VALUE)
        {
            return nullptr;
        }
        std::unique_ptr<Device> pFound;

        SP_DEVICE_INTERFACE_DATA interfaceData{};
        interfaceData.cbSize = sizeof(interfaceData);
        for (DWORD index = 0; SetupDiEnumDeviceInterfaces(info, nullptr, &hidGuid, index, &interfaceData); ++index)
        {
            DWORD size = 0;
            SetupDiGetDeviceInterfaceDetailW(info, &interfaceData, nullptr, 0, &size, nullptr);
            if (size == 0)
            {
                continue;
            }
            std::vector<unsigned char> buffer(size);
            auto* pDetail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
            pDetail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
            if (!SetupDiGetDeviceInterfaceDetailW(info, &interfaceData, pDetail, size, nullptr, nullptr))
            {
                continue;
            }

            if (!isProControllerPath(pDetail->DevicePath))
            {
                continue;
            }
            HANDLE handle = CreateFileW(pDetail->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                        OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
            if (handle == INVALID_HANDLE_VALUE)
            {
                continue;
            }
            HIDD_ATTRIBUTES attributes{};
            attributes.Size = sizeof(attributes);
            if (!HidD_GetAttributes(handle, &attributes) || attributes.VendorID != kNintendo || attributes.ProductID != kProController)
            {
                CloseHandle(handle);
                continue;
            }

            auto pDevice = std::make_unique<Device>();
            pDevice->handle = handle;
            PHIDP_PREPARSED_DATA pPreparsed = nullptr;
            HIDP_CAPS caps{};
            if (HidD_GetPreparsedData(handle, &pPreparsed))
            {
                HidP_GetCaps(pPreparsed, &caps);
                HidD_FreePreparsedData(pPreparsed);
            }
            pDevice->input.resize(caps.InputReportByteLength > 0 ? caps.InputReportByteLength : 362);
            pDevice->outputLength = caps.OutputReportByteLength > 0 ? caps.OutputReportByteLength : 49;
            pDevice->readEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            pDevice->readOverlap.hEvent = pDevice->readEvent;
            pDevice->requestFullReports(now);
            pFound = std::move(pDevice);
            break;
        }
        SetupDiDestroyDeviceInfoList(info);
        return pFound;
    }

    void SwitchProController::close()
    {
        mpDevice.reset();
        mState = SwitchProState{};
        mLastReport = -1.0;
    }

    void SwitchProController::update(double now, bool nintendoConnected)
    {
        if (mpDevice == nullptr && mSearch.valid())
        {
            if (mSearch.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                return;
            }
            mpDevice = mSearch.get();
            mReports = 0;
            mLastReport = -1.0;
        }
        if (mpDevice == nullptr)
        {
            if (nintendoConnected && now >= mNextSearch)
            {
                mNextSearch = now + kSearchInterval;
                mSearch = std::async(std::launch::async, &SwitchProController::search, now);
            }
            return;
        }

        Device& device = *mpDevice;
        for (int read = 0; read < 32; ++read)
        {
            if (!device.reading)
            {
                ResetEvent(device.readEvent);
                DWORD got = 0;
                if (ReadFile(device.handle, device.input.data(), (DWORD)device.input.size(), &got, &device.readOverlap))
                {
                    parse(device.input.data(), got, now);
                    continue;
                }
                if (GetLastError() != ERROR_IO_PENDING)
                {
                    close();
                    return;
                }
                device.reading = true;
            }
            DWORD got = 0;
            if (!GetOverlappedResult(device.handle, &device.readOverlap, &got, FALSE))
            {
                if (GetLastError() == ERROR_IO_INCOMPLETE)
                {
                    break;
                }
                close(); // Unplugged or switched off
                return;
            }
            device.reading = false;
            parse(device.input.data(), got, now);
        }

        // A controller that stays quiet may have missed the request, or been reset by another program
        bool quiet = mLastReport < 0.0 || now - mLastReport > 1.0;
        if (quiet && now - device.lastRequest > 3.0)
        {
            device.requestFullReports(now);
        }
    }
#else
    struct SwitchProController::Device
    {
    };

    SwitchProController::SwitchProController() = default;

    SwitchProController::~SwitchProController() = default;

    bool SwitchProController::isOpen() const
    {
        return false;
    }

    bool SwitchProController::isLive(double) const
    {
        return false;
    }

    void SwitchProController::close()
    {
    }

    void SwitchProController::update(double now, bool)
    {
        mNextSearch = now; // Nothing to search for without Windows' HID access
    }
#endif

    void SwitchProController::parse(const unsigned char* pData, unsigned long length, double now)
    {
        if (length < 12)
        {
            return;
        }
        SwitchProState state;
        unsigned char id = pData[0];
        if (id == 0x30 || id == 0x21 || id == 0x31)
        {
            // Full reports: three button bytes (right side, shared, left side) then two packed 12-bit sticks
            unsigned char right = pData[3];
            unsigned char shared = pData[4];
            unsigned char left = pData[5];
            state.y = (right & 0x01) != 0;
            state.x = (right & 0x02) != 0;
            state.b = (right & 0x04) != 0;
            state.a = (right & 0x08) != 0;
            state.r = (right & 0x40) != 0;
            state.zr = (right & 0x80) != 0;
            state.minus = (shared & 0x01) != 0;
            state.plus = (shared & 0x02) != 0;
            state.rightStick = (shared & 0x04) != 0;
            state.leftStick = (shared & 0x08) != 0;
            state.home = (shared & 0x10) != 0;
            state.capture = (shared & 0x20) != 0;
            state.down = (left & 0x01) != 0;
            state.up = (left & 0x02) != 0;
            state.right = (left & 0x04) != 0;
            state.left = (left & 0x08) != 0;
            state.l = (left & 0x40) != 0;
            state.zl = (left & 0x80) != 0;
            state.leftX = stickValue(pData[6] | ((pData[7] & 0x0F) << 8));
            state.leftY = stickValue((pData[7] >> 4) | (pData[8] << 4));
            state.rightX = stickValue(pData[9] | ((pData[10] & 0x0F) << 8));
            state.rightY = stickValue((pData[10] >> 4) | (pData[11] << 4));
        }
        else if (id == 0x3F)
        {
            // Simple reports: two button bytes, a hat, then four 16-bit sticks with down as positive
            unsigned char first = pData[1];
            unsigned char second = pData[2];
            unsigned char hat = pData[3];
            state.b = (first & 0x01) != 0;
            state.a = (first & 0x02) != 0;
            state.y = (first & 0x04) != 0;
            state.x = (first & 0x08) != 0;
            state.l = (first & 0x10) != 0;
            state.r = (first & 0x20) != 0;
            state.zl = (first & 0x40) != 0;
            state.zr = (first & 0x80) != 0;
            state.minus = (second & 0x01) != 0;
            state.plus = (second & 0x02) != 0;
            state.leftStick = (second & 0x04) != 0;
            state.rightStick = (second & 0x08) != 0;
            state.home = (second & 0x10) != 0;
            state.capture = (second & 0x20) != 0;
            state.up = hat == 7 || hat == 0 || hat == 1;
            state.right = hat >= 1 && hat <= 3;
            state.down = hat >= 3 && hat <= 5;
            state.left = hat >= 5 && hat <= 7;
            state.leftX = wideStickValue(pData[4] | (pData[5] << 8));
            state.leftY = -wideStickValue(pData[6] | (pData[7] << 8));
            state.rightX = wideStickValue(pData[8] | (pData[9] << 8));
            state.rightY = -wideStickValue(pData[10] | (pData[11] << 8));
        }
        else
        {
            return;
        }
        mState = state;
        mLastReport = now;
        ++mReports;
        mReportId = id;
        int first = id == 0x3F ? 1 : 3;
        for (int index = 0; index < 3; ++index)
        {
            mButtonBytes[index] = pData[first + index];
        }
    }
}
