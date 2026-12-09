#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Little-endian byte packing for network messages; a Reader that runs out of bytes reads zeros and reports !ok()
namespace wire
{
    class Writer
    {
    public:
        void u8(std::uint8_t value) { mBytes.push_back(value); }

        void u16(std::uint16_t value)
        {
            u8((std::uint8_t)(value & 0xFF));
            u8((std::uint8_t)(value >> 8));
        }

        void u32(std::uint32_t value)
        {
            u16((std::uint16_t)(value & 0xFFFF));
            u16((std::uint16_t)(value >> 16));
        }

        void text(const std::string& value)
        {
            std::size_t size = value.size() > 255 ? 255 : value.size();
            u8((std::uint8_t)size);
            mBytes.insert(mBytes.end(), value.begin(), value.begin() + (std::ptrdiff_t)size);
        }

        void bytes(const std::vector<std::uint8_t>& value)
        {
            u32((std::uint32_t)value.size());
            mBytes.insert(mBytes.end(), value.begin(), value.end());
        }

        std::vector<std::uint8_t> take() { return std::move(mBytes); }

    private:
        std::vector<std::uint8_t> mBytes;
    };

    class Reader
    {
    public:
        Reader(const std::uint8_t* pData, std::size_t size) : mpData(pData), mSize(size) {}

        std::uint8_t u8()
        {
            if (mAt >= mSize)
            {
                mOk = false;
                return 0;
            }
            return mpData[mAt++];
        }

        std::uint16_t u16()
        {
            std::uint16_t low = u8();
            return (std::uint16_t)(low | (u8() << 8));
        }

        std::uint32_t u32()
        {
            std::uint32_t low = u16();
            return low | ((std::uint32_t)u16() << 16);
        }

        std::string text()
        {
            std::size_t size = u8();
            if (mAt + size > mSize)
            {
                mOk = false;
                return {};
            }
            std::string value(reinterpret_cast<const char*>(mpData + mAt), size);
            mAt += size;
            return value;
        }

        std::vector<std::uint8_t> bytes()
        {
            std::size_t size = u32();
            if (size > mSize - mAt || !mOk)
            {
                mOk = false;
                return {};
            }
            std::vector<std::uint8_t> value(mpData + mAt, mpData + mAt + size);
            mAt += size;
            return value;
        }

        bool ok() const { return mOk; }
        bool atEnd() const { return mAt >= mSize; }

    private:
        const std::uint8_t* mpData;
        std::size_t mSize;
        std::size_t mAt = 0;
        bool mOk = true;
    };
}
