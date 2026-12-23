/*!
 * mana (library)
 *
 * @author	Shun Moriya
 * @date	2026-
 */

#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>

namespace mana
{
	inline void FrameBuffer::Clear()
	{
		mActiveCount = 0;
		mUsedSize = 0;
	}

	inline void FrameBuffer::Allocate(const address_t size)
	{
		if (size > std::numeric_limits<address_t>::max() - mUsedSize)
			throw std::bad_alloc();

		if (mActiveCount == 0 ||
			size > mSegments[mActiveCount - 1].mCapacity - (mUsedSize - mSegments[mActiveCount - 1].mBase))
		{
			OpenSegment(size);
		}

		const Segment& segment = mSegments[mActiveCount - 1];
		std::memset(static_cast<uint8_t*>(segment.mMemory.get()) + (mUsedSize - segment.mBase), 0, size);
		mUsedSize += size;
	}

	inline void FrameBuffer::Release(const address_t size)
	{
		MANA_ASSERT(size <= mUsedSize);
		SetSize(mUsedSize - size);
	}

	template<typename T>
	inline T* FrameBuffer::GetAddressFromBottom(const address_t index) const
	{
		MANA_ASSERT(mActiveCount > 0);
		const Segment& segment = mSegments[mActiveCount - 1];
		const address_t usedSizeInSegment = mUsedSize - segment.mBase;
		MANA_ASSERT(0 < index && index <= usedSizeInSegment);
		void* address = static_cast<uint8_t*>(segment.mMemory.get()) + (usedSizeInSegment - index);
		return static_cast<T*>(address);
	}

	inline address_t FrameBuffer::GetSize() const
	{
		return mUsedSize;
	}

	inline void FrameBuffer::SetSize(const address_t size)
	{
		MANA_ASSERT(size <= mUsedSize);
		mUsedSize = size;

		// セグメントの先頭まで戻ったら、呼び出し元のフレームがある前のセグメントを現在に戻します
		while (mActiveCount > 0 && size <= mSegments[mActiveCount - 1].mBase)
			--mActiveCount;
	}

	inline void FrameBuffer::OpenSegment(const address_t size)
	{
		if (mActiveCount == mSegments.size())
			mSegments.emplace_back();

		Segment& segment = mSegments[mActiveCount];
		if (segment.mMemory == nullptr || segment.mCapacity < size)
		{
			const address_t grownCapacity = mActiveCount == 0
				? MinimumCapacity
				: std::min(mSegments[mActiveCount - 1].mCapacity, MaximumGrowth / 2) * 2;
			const address_t capacity = std::max(size, grownCapacity);

			void* memory = std::malloc(capacity);
			if (memory == nullptr)
				throw std::bad_alloc();
			segment.mMemory.reset(memory);
			segment.mCapacity = capacity;
		}
		segment.mBase = mUsedSize;
		++mActiveCount;
	}
}
