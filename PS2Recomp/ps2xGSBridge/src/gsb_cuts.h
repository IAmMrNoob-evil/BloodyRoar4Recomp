// SPDX-FileCopyrightText: 2026 PS2Recomp contributors
// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

// PCSX2's reader (GSState::Transfer) goes on with a command (a GIFtag and its data) in the next packet, but only
// if a packed one was cut between two of its loops. After a cut inside a loop it can count down from zero and read
// on past the end of the data until the program crashes. PCSX2 itself never cuts there; our packets end where a
// DMA transfer ends. So this follows each path's commands and keeps the start of a cut loop back until the rest is
// there.
namespace gsb
{
	class Cuts
	{
	public:
		struct Piece
		{
			const uint8_t* data;
			uint32_t qwc;
		};

		// A command is open, but these are whole ones up to an end mark (EOP), so not its rest: something was wrong with
		// it, and going on with it would make garbage of everything from here on. The caller resets PCSX2's path, too.
		bool startsOver(const uint8_t* data, uint32_t qwc)
		{
			if (m_left == 0 || !whole(data, qwc))
				return false;
			m_left = m_loop = 0;
			m_held.clear();
			return true;
		}

		// What to hand over now. The data stays valid until the next call. qwc can be 0.
		Piece next(const uint8_t* data, uint32_t qwc)
		{
			if (!m_held.empty())
			{
				m_joined.swap(m_held);
				m_held.clear();
				m_joined.insert(m_joined.end(), data, data + static_cast<size_t>(qwc) * 16);
				data = m_joined.data();
				qwc = static_cast<uint32_t>(m_joined.size() / 16);
			}
			uint32_t at = 0;
			while (at < qwc)
			{
				if (m_left == 0)
				{
					readTag(data + static_cast<size_t>(at) * 16);
					++at;
					continue;
				}
				const uint32_t take = std::min(m_left, qwc - at);
				m_left -= take;
				at += take;
			}
			// Whole loops are left if the cut was between two of them.
			const uint32_t missing = m_loop ? m_left % m_loop : 0;
			if (missing == 0)
				return {data, qwc};
			const uint32_t back = m_loop - missing; // it starts in this packet: what was held back comes first
			m_left += back;
			qwc -= back;
			m_held.assign(data + static_cast<size_t>(qwc) * 16, data + static_cast<size_t>(qwc + back) * 16);
			++m_count;
			return {data, qwc};
		}

		uint64_t count() const { return m_count; } // of cuts inside a loop
		uint32_t left() const { return m_left; }   // quadwords the open command still needs

		void reset() { *this = Cuts(); }

	private:
		static bool whole(const uint8_t* data, uint32_t qwc)
		{
			Cuts reader;
			bool end = false;
			for (uint32_t at = 0; at < qwc;)
			{
				reader.readTag(data + static_cast<size_t>(at) * 16);
				end = (data[static_cast<size_t>(at) * 16 + 1] & 0x80) != 0;
				if (reader.m_left > qwc - at - 1)
					return false;
				at += 1 + reader.m_left;
			}
			return end;
		}

		void readTag(const uint8_t* tag)
		{
			uint64_t low;
			std::memcpy(&low, tag, 8);
			const uint32_t loops = static_cast<uint32_t>(low & 0x7FFF), format = static_cast<uint32_t>(low >> 58) & 3;
			const uint32_t registers = (low >> 60) ? static_cast<uint32_t>(low >> 60) : 16;
			m_loop = 0; // the others can be cut anywhere
			if (format == 0)
				m_loop = registers, m_left = loops * registers;
			else if (format == 1)
				m_left = (loops * registers + 1) / 2; // two in a quadword
			else
				m_left = loops;
		}

		uint32_t m_left = 0; // quadwords of the open command still to come
		uint32_t m_loop = 0; // and in one of its loops, if it is a packed one
		uint64_t m_count = 0;
		std::vector<uint8_t> m_held, m_joined;
	};
} // namespace gsb
