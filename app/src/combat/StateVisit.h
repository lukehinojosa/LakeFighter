#pragma once

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

#include "MoveData.h"

// The simulation lists its state once through visitState(visitor); these visitors turn that list into a checksum or a
// snapshot written or read, so the three never drift apart. Moves go by their place in the move list, not by pointer.
namespace state
{
    inline int moveIndex(const MoveData* pMove, const CharacterData& data)
    {
        if (pMove == nullptr)
        {
            return -1;
        }
        int index = 0;
        for (const auto& entry : data.moves)
        {
            if (&entry.second == pMove)
            {
                return index;
            }
            ++index;
        }
        return -2; // A move from another character, such as the throw that is holding this fighter
    }

    inline const MoveData* moveAt(int index, const CharacterData& data)
    {
        if (index < 0)
        {
            return nullptr;
        }
        for (const auto& entry : data.moves)
        {
            if (index-- == 0)
            {
                return &entry.second;
            }
        }
        return nullptr;
    }

    class Hasher
    {
    public:
        static constexpr bool READING = false;

        template<typename T>
        void value(const T& field)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            unsigned char bytes[sizeof(T)];
            std::memcpy(bytes, &field, sizeof(T));
            for (unsigned char byte : bytes)
            {
                mHash = (mHash ^ byte) * 16777619u;
            }
        }

        void move(const MoveData* const& pMove, const CharacterData& data) { value(moveIndex(pMove, data)); }
        void count(std::size_t size) { value((std::uint32_t)size); }
        std::uint32_t get() const { return mHash; }

    private:
        std::uint32_t mHash = 2166136261u;
    };

    class Writer
    {
    public:
        static constexpr bool READING = false;

        template<typename T>
        void value(const T& field)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            const auto* pBytes = reinterpret_cast<const std::uint8_t*>(&field);
            mBytes.insert(mBytes.end(), pBytes, pBytes + sizeof(T));
        }

        void move(const MoveData* const& pMove, const CharacterData& data) { value((std::int16_t)moveIndex(pMove, data)); }
        void count(std::size_t size) { value((std::uint32_t)size); }
        std::vector<std::uint8_t>& bytes() { return mBytes; }

    private:
        std::vector<std::uint8_t> mBytes;
    };

    class Reader
    {
    public:
        static constexpr bool READING = true;

        Reader(const std::uint8_t* pData, std::size_t size) : mpData(pData), mSize(size) {}

        template<typename T>
        void value(T& field)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            if (mOffset + sizeof(T) > mSize)
            {
                mOk = false;
                return;
            }
            std::memcpy(&field, mpData + mOffset, sizeof(T));
            mOffset += sizeof(T);
        }

        void move(const MoveData*& pMove, const CharacterData& data)
        {
            std::int16_t index = -1;
            value(index);
            if (index != -2)
            {
                pMove = moveAt(index, data); // A borrowed move is left as it was
            }
        }

        // Sizes read back are capped, so a damaged snapshot can't ask for a huge allocation
        void count(std::size_t& size)
        {
            std::uint32_t stored = 0;
            value(stored);
            size = stored <= 256 ? stored : 0;
            mOk = mOk && stored <= 256;
        }

        bool ok() const { return mOk && mOffset == mSize; }

    private:
        const std::uint8_t* mpData;
        std::size_t mSize;
        std::size_t mOffset = 0;
        bool mOk = true;
    };

    template<typename V>
    void visitHit(V& v, HitData& hit)
    {
        v.value(hit.damage);
        v.value(hit.hitstun);
        v.value(hit.blockstun);
        v.value(hit.hitstop);
        v.value(hit.pushbackHit);
        v.value(hit.pushbackBlock);
        v.value(hit.guard);
        v.value(hit.knockdown);
    }

    template<typename V>
    void visitInput(V& v, InputFrame& input)
    {
        v.value(input.direction);
        v.value(input.held);
        v.value(input.pressed);
        v.value(input.released);
    }

    // A list of moves: its length, then each one
    template<typename V>
    void visitMoves(V& v, std::vector<const MoveData*>& moves, const CharacterData& data)
    {
        if constexpr (V::READING)
        {
            std::size_t size = 0;
            v.count(size);
            moves.assign(size, nullptr);
        }
        else
        {
            v.count(moves.size());
        }
        for (const MoveData*& pMove : moves)
        {
            v.move(pMove, data);
        }
    }
}
