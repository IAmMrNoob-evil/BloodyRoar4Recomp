#ifndef PS2_GAME_BR4_SCRIPT_H
#define PS2_GAME_BR4_SCRIPT_H

#include "ps2_game_br4_menus.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

// Making code for Bloody Roar 4's scripts (.seq): what the files that change its screens share.
namespace ps2_game_br4_script
{
    using ps2_game_br4_menus::kArena;

    // Instructions, as the first word of each (group, op, two bytes more).
    constexpr uint32_t op(uint8_t group, uint8_t code, uint8_t c = 0, uint8_t d = 0)
    {
        return group | (uint32_t{code} << 8) | (uint32_t{c} << 16) | (uint32_t{d} << 24);
    }
    constexpr uint32_t kReturn = op(0x01, 0x45), kJump = op(0x01, 0x32), kCall = op(0x01, 0x3C),
                       kNewElement = op(0x1E, 0x00, 1), kPosition = op(0x1E, 0x04), kSetText = op(0x1E, 0x12, 1), kParent = op(0x1E, 0x08),
                       kUse = op(0x1E, 0x01), kPicture = op(0x1E, 0x0B), kMirror = op(0x1E, 0x0C), kBlend = op(0x1E, 0x0D), kFont = op(0x1E, 0x12),
                       kTextShadow = op(0x1E, 0x12, 9), kTextCentre = op(0x1E, 0x12, 0x0D),
                       kVisible = op(0x1E, 0x14, 3), kHidden = op(0x1E, 0x14, 4), kColor = op(0x21, 0x01),
                       kSetVar = op(0x23, 0x00), kScale = op(0x20, 0x00), kStretch = op(0x20, 0x01), kPulse = op(0x20, 0x06),
                       kSlide = op(0x1F, 0x03), kMoveTo = op(0x1F, 0x02), kSetShared = op(0x1D, 0x12, 2), kLoadPictures = op(0x1D, 0x05), kNumberPicture = op(0x1D, 0x07), kSound = op(0x16, 0x05, 0x3F),
                       kSetFlags = op(0x04, 0x0E, 0x7C); // in the session's first word, then 0, 0x3F, the flags

    // The instruction group of our own (ps2_game_br4_menus::kHandlerEntry). Its ops from kGridOps on are the
    // character grid's (ps2_game_br4_grid), those below the menus'.
    constexpr uint8_t kOurs = 0x24;
    constexpr uint8_t kGridOps = 0x10;
    constexpr uint8_t kFightOps = 0x20; // from here on they are the fight's (ps2_game_br4_fight)
    constexpr uint8_t kStageOps = 0x30; // stage select's (ps2_game_br4_stages)

    // Variables of the screen's UI context, as operands.
    constexpr uint32_t var(uint32_t n) { return 0x7FFFFF00u + n; }
    constexpr uint32_t kCurrentContext = 0x00407668u; // of the UI script running now

    // The arena starts with a ring for made code (used within the frame); after it is what has to stay.
    constexpr uint32_t kRingEnd = 0x000EA000u;
    constexpr uint32_t kStageEnd = 0x000EB000u; // up to here is ps2_game_br4_stages'

    struct Memory
    {
        uint8_t *ram;
        uint32_t size;
        bool fits(uint32_t address, uint32_t bytes) const
        {
            address &= 0x1FFFFFFFu;
            return address >= 0x1000u && address <= size && bytes <= size - address;
        }
        uint32_t get(uint32_t address) const
        {
            uint32_t value = 0;
            if (fits(address, 4))
                std::memcpy(&value, ram + (address & 0x1FFFFFFFu), 4);
            return value;
        }
        void put(uint32_t address, uint32_t value) const
        {
            if (fits(address, 4))
                std::memcpy(ram + (address & 0x1FFFFFFFu), &value, 4);
        }
        void text(uint32_t address, const std::string &text, size_t room) const
        {
            std::memset(ram + address, 0, room);
            std::memcpy(ram + address, text.data(), std::min(text.size(), room - 1));
        }
    };

    // Script code under construction.
    struct Code
    {
        std::vector<uint32_t> words;
        void operator()(std::initializer_list<uint32_t> more) { words.insert(words.end(), more); }
        // A name in the code, filled up with zeros (at least one) to a number of words.
        void name(const std::string &text, size_t room)
        {
            const size_t at = words.size();
            words.resize(at + room);
            std::memcpy(words.data() + at, text.data(), std::min(text.size(), room * 4 - 1));
        }
    };

    // Puts code in the ring; returns its address (0: too long). Only on the game's thread.
    inline uint32_t emit(const Memory &memory, const Code &code)
    {
        static uint32_t s_ring = kArena;
        const uint32_t bytes = static_cast<uint32_t>(code.words.size() * 4u);
        if (bytes > kRingEnd - kArena)
            return 0;
        if (s_ring + bytes > kRingEnd)
            s_ring = kArena;
        const uint32_t at = s_ring;
        std::memcpy(memory.ram + at, code.words.data(), bytes);
        s_ring += bytes;
        return at;
    }
}

#endif
