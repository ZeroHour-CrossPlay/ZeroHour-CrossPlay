/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// FILE: QrCode.h ////////////////////////////////////////////////////////////
// GeneralsX @feature ClaudeCode 24/12/2026 Small QR code encoder for the "Copy to phone" window: bytes only,
// error correction level L, versions 1 to 5 (up to 106 characters), always mask 0.

#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

class QrCode
{
public:
	/// Modules per side without the white border, 0 if the text is too long.
	int size() const { return m_size; }
	bool isDark(int x, int y) const { return m_dark[y * m_size + x] != 0; }

	explicit QrCode(const std::string &text)
	{
		static const int DATA_BYTES[] = { 19, 34, 55, 80, 108 };
		static const int CHECK_BYTES[] = { 7, 10, 15, 20, 26 };
		int version = 1;
		while (version <= 5 && (int)text.size() + 2 > DATA_BYTES[version - 1])
			++version;
		if (version > 5)
			return;
		const int dataBytes = DATA_BYTES[version - 1];
		const int checkBytes = CHECK_BYTES[version - 1];

		// Mode "bytes", length, text, end mark: the 4 bit mode shifts everything by half a byte.
		std::vector<uint8_t> bytes;
		uint8_t half = 4;
		const auto push = [&](uint8_t value) {
			bytes.push_back((uint8_t)(half << 4 | value >> 4));
			half = value & 15;
		};
		push((uint8_t)text.size());
		for (char c : text)
			push((uint8_t)c);
		bytes.push_back((uint8_t)(half << 4));
		for (uint8_t pad = 0xEC; (int)bytes.size() < dataBytes; pad ^= 0xEC ^ 0x11)
			bytes.push_back(pad);

		// Reed-Solomon check bytes
		std::vector<uint8_t> divisor(checkBytes);
		divisor.back() = 1;
		uint8_t root = 1;
		for (int i = 0; i < checkBytes; ++i)
		{
			for (int j = 0; j < checkBytes; ++j)
				divisor[j] = multiply(divisor[j], root) ^ (j + 1 < checkBytes ? divisor[j + 1] : 0);
			root = multiply(root, 2);
		}
		std::vector<uint8_t> check(checkBytes);
		for (int i = 0; i < dataBytes; ++i)
		{
			const uint8_t factor = bytes[i] ^ check[0];
			check.erase(check.begin());
			check.push_back(0);
			for (int j = 0; j < checkBytes; ++j)
				check[j] ^= multiply(divisor[j], factor);
		}
		bytes.insert(bytes.end(), check.begin(), check.end());

		m_size = 17 + 4 * version;
		m_dark.assign(m_size * m_size, 0);
		m_fixed.assign(m_size * m_size, 0);
		drawFixedParts(version);
		drawBytes(bytes);
	}

private:
	static uint8_t multiply(uint8_t a, uint8_t b)
	{
		int result = 0;
		for (int i = 7; i >= 0; --i)
			result = (result << 1) ^ ((result >> 7) * 0x11D) ^ ((b >> i & 1) * a);
		return (uint8_t)result;
	}

	void set(int x, int y, bool dark)
	{
		if (x < 0 || y < 0 || x >= m_size || y >= m_size)
			return;
		m_dark[y * m_size + x] = dark;
		m_fixed[y * m_size + x] = 1;
	}

	void drawFixedParts(int version)
	{
		for (int i = 0; i < m_size; ++i)
		{
			set(6, i, i % 2 == 0);
			set(i, 6, i % 2 == 0);
		}
		const int corners[3][2] = { { 3, 3 }, { m_size - 4, 3 }, { 3, m_size - 4 } };
		for (const auto &corner : corners)
			for (int dy = -4; dy <= 4; ++dy)
				for (int dx = -4; dx <= 4; ++dx)
				{
					const int ring = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
					set(corner[0] + dx, corner[1] + dy, ring != 2 && ring != 4);
				}
		if (version > 1)
			for (int dy = -2; dy <= 2; ++dy)
				for (int dx = -2; dx <= 2; ++dx)
					set(m_size - 7 + dx, m_size - 7 + dy, (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) != 1);

		// Level L and mask 0 with their check bits, once around the first corner and once split over the others.
		const int format = 0x77C4;
		const auto bit = [&](int i) { return (format >> i & 1) != 0; };
		for (int i = 0; i <= 5; ++i)
			set(8, i, bit(i));
		set(8, 7, bit(6));
		set(8, 8, bit(7));
		set(7, 8, bit(8));
		for (int i = 9; i < 15; ++i)
			set(14 - i, 8, bit(i));
		for (int i = 0; i < 8; ++i)
			set(m_size - 1 - i, 8, bit(i));
		for (int i = 8; i < 15; ++i)
			set(8, m_size - 15 + i, bit(i));
		set(8, m_size - 8, true);
	}

	void drawBytes(const std::vector<uint8_t> &bytes)
	{
		size_t index = 0;
		for (int right = m_size - 1; right >= 1; right -= 2)
		{
			if (right == 6)
				right = 5;
			for (int step = 0; step < m_size; ++step)
				for (int j = 0; j < 2; ++j)
				{
					const int x = right - j;
					const bool upward = ((right + 1) & 2) == 0;
					const int y = upward ? m_size - 1 - step : step;
					if (m_fixed[y * m_size + x])
						continue;
					bool dark = false;
					if (index < bytes.size() * 8)
					{
						dark = (bytes[index >> 3] >> (7 - (index & 7)) & 1) != 0;
						++index;
					}
					m_dark[y * m_size + x] = dark ^ ((x + y) % 2 == 0);
				}
		}
	}

	int m_size = 0;
	std::vector<uint8_t> m_dark;
	std::vector<uint8_t> m_fixed;
};
