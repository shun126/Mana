/*!
 * mana (library)
 *
 * @author	Shun Moriya
 * @date	2026-
 */

#pragma once
#include "Assert.h"
#include <cstdint>
#include <cstring>

namespace mana
{
	inline address_t DataLayout::GetSize(const char* layout)
	{
		address_t size = 0;
		while (*layout != '\0')
		{
			address_t count;
			const char code = Next(layout, count);
			size += GetElementSize(code) * count;
		}
		return size;
	}

	inline bool DataLayout::IsEqual(const char* layout, const void* left, const void* right)
	{
		const uint8_t* leftBytes = static_cast<const uint8_t*>(left);
		const uint8_t* rightBytes = static_cast<const uint8_t*>(right);

		while (*layout != '\0')
		{
			address_t count;
			const char code = Next(layout, count);
			const address_t elementSize = GetElementSize(code);

			switch (code)
			{
			case Padding:
				break;

			case Float:
				for (address_t i = 0; i < count; ++i)
				{
					float_t leftValue, rightValue;
					std::memcpy(&leftValue, leftBytes + i * elementSize, sizeof(leftValue));
					std::memcpy(&rightValue, rightBytes + i * elementSize, sizeof(rightValue));
					if (!(leftValue == rightValue))
						return false;
				}
				break;

			case String:
				for (address_t i = 0; i < count; ++i)
				{
					const char* leftText;
					const char* rightText;
					std::memcpy(&leftText, leftBytes + i * elementSize, sizeof(leftText));
					std::memcpy(&rightText, rightBytes + i * elementSize, sizeof(rightText));
					if (leftText == rightText)
						continue;
					if (leftText == nullptr || rightText == nullptr || std::strcmp(leftText, rightText) != 0)
						return false;
				}
				break;

			default:
				if (std::memcmp(leftBytes, rightBytes, elementSize * count) != 0)
					return false;
				break;
			}

			leftBytes += elementSize * count;
			rightBytes += elementSize * count;
		}
		return true;
	}

	inline char DataLayout::Next(const char*& layout, address_t& count)
	{
		count = 0;
		while ('0' <= *layout && *layout <= '9')
			count = count * 10 + static_cast<address_t>(*layout++ - '0');
		if (count == 0)
			count = 1;
		return *layout++;
	}

	inline address_t DataLayout::GetElementSize(const char code)
	{
		switch (code)
		{
		case Padding:	return 1;
		case Int8:		return sizeof(int8_t);
		case Int16:		return sizeof(int16_t);
		case Int:		return sizeof(int_t);
		case Float:		return sizeof(float_t);
		case Pointer:	return sizeof(void*);
		case String:	return sizeof(const char*);
		default:
			MANA_BUG("illegal data layout");
		}
	}
}
