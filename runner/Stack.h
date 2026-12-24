/*!
 * mana (library)
 *
 * \author	Shun Moriya
 * \date	2016-
 */

#pragma once
#include "common/Platform.h"
#include "common/Noncopyable.h"
#include "common/OutputStream.h"
#include <memory>
#include <utility>

namespace mana
{
	class Actor;

	/*!
	 * Stack memory for VM, allocating memory from the heap on each push;
	 * pop does not shrink the memory used.
	 */
	class Stack final : Noncopyable
	{
	public:
		Stack();
		Stack(const Stack&) = delete;
		Stack(Stack&&) noexcept = delete;
		Stack& operator=(const Stack&) = delete;
		Stack& operator=(Stack&&) noexcept = delete;
		~Stack() = default;

		void Serialize(const std::shared_ptr<OutputStream>& stream) const;
		void Deserialize(const std::shared_ptr<OutputStream>& stream);

		/*!
		 * Set the size used to 0. No memory is released.
		 */
		void Clear();

		/*!
		 * Duplicate the pushed value;
		 * if Data was pushed, the first 8 bytes (4 bytes in 32-bit environment) will be duplicated.
		 */
		void Duplicate();

		/**
		 * Duplicate the data pushed last by Push(const void*, address_t).
		 * Push(const void*, address_t) で最後に積んだデータを複製します。
		 * @param[in]	size	Number of bytes, the same as when it was pushed / 積んだときと同じバイト数
		 */
		void DuplicateData(const address_t size);

		/**
		 * Exchange the last two pushed values. They must not be data pushed by Push(const void*, address_t).
		 * 最後に積んだ2つの値を入れ替えます。Push(const void*, address_t) で積んだデータには使えません。
		 */
		void Swap();

		/*!
		 * Shrink stack by specified size
		 * @param[in]	size	size to shrink
		 */
		void Remove(const address_t size);

		/**
		 * Remove data pushed by Push(const void*, address_t). Pass the same number of bytes, because
		 * the size is rounded up to whole slots.
		 * Push(const void*, address_t) で積んだデータを取り除きます。大きさはスロット単位に
		 * 切り上げるため、積んだときと同じバイト数を渡してください。
		 * @param[in]	size	Number of bytes / バイト数
		 */
		void RemoveData(const address_t size);

		/*!
		 * Push value
		 * @tparam		T		Specify the arithmetic or pointer type
		 * @param[in]	value	Value to push
		 */
		template<typename T>
		void Push(T value);

		/*!
		 * Push memory contents
		 * @param[in]	buffer	Address to push
		 * @param[in]	size	Size to push
		 */
		void Push(const void* buffer, const address_t size);

		/*!
		 * Pop value
		 * @tparam		T		Specify the arithmetic or pointer type
		 * @return		Value to pop
		 */
		template<typename T>
		T Pop();

		/*!
		 * Pop memory contents
		 * @param[in]	buffer	Address to pop
		 * @param[in]	size	Size to pop
		 */
		void PopData(void* buffer, const address_t size);

		/*!
		 * Get the value of the specified position.
		 * @tparam		T		Specify the arithmetic or pointer type
		 * @param[in]	index	Position to get value
		 * @return		Value to pop
		 */
		template<typename T>
		T Get(const address_t index) const;

		/*!
		 * Get the address of the specified location.
		 * @param[in]	index	Position to get address
		 * @return		Address of stack
		 */
		void* GetAddress(const address_t index) const;

		/**
		 * Get the address of data pushed by Push(const void*, address_t).
		 * Push(const void*, address_t) で積んだデータのアドレスを取得します。
		 * @param[in]	size	Number of bytes of one value / 1つの値のバイト数
		 * @param[in]	index	0 for the value pushed last, 1 for the one before it, and so on
		 *						最後に積んだ値が0、その前の値が1です
		 * @return		Address of the value / 値のアドレス
		 */
		[[nodiscard]] const void* GetDataAddress(const address_t size, const address_t index) const;

		/*!
		 * Sets a value at the specified position
		 * @tparam		T		Specify the arithmetic or pointer type
		 * @param[in]	index	Position to set address
		 * @param[in]	value	Value to set
		 */
		template<typename T>
		void Set(const address_t index, T value);

		/*!
		 * Get the size of the stack.
		 * @return	Stack Size
		 */
		address_t GetSize() const;

		/*!
		 * Set the stack size.
		 * Do not specify a size larger than you have allocated.
		 * @param[in]	size	Stack Size
		 */
		void SetSize(const address_t size);

		/*!
		 * Compare stacks.
		 * @param[in]	other	Compare Stacks
		 * @return		If true, same content
		 */
		bool operator==(const Stack& other) const;
	
	private:
		static address_t GetAlignmentSize(const address_t size);
		void AllocateBegin(const address_t gainSize);
		void AllocateEnd(const address_t gainSize);
		void Deallocate(const address_t releaseSize);

	private:
		union Buffer
		{
			Actor* mActorPointer;
			const char* mStringPointer;
			void* mVoidPointer;
			int_t mInteger;
			float_t mFloat;

			explicit operator Actor*() const { return mActorPointer; }
			explicit operator const char*() const { return mStringPointer; }
			explicit operator void*() const { return mVoidPointer; }
			explicit operator int32_t() const { return static_cast<int32_t>(mInteger); }
			explicit operator int64_t() const { return static_cast<int64_t>(mInteger); }
			explicit operator float() const { return static_cast<float>(mFloat); }
			explicit operator double() const { return static_cast<double>(mFloat); }
			explicit operator bool() const { return mInteger != 0; }

			void Set(Actor* actorPointer) { mActorPointer = actorPointer; }
			void Set(const char* stringPointer) { mStringPointer = stringPointer; }
			void Set(void* voidPointer) { mVoidPointer = voidPointer; }
			void Set(const int32_t value) { mInteger = static_cast<int_t>(value); }
			void Set(const int64_t value) { mInteger = static_cast<int_t>(value); }
			void Set(const float value) { mFloat = static_cast<float_t>(value); }
			void Set(const double value) { mFloat = static_cast<float_t>(value); }

			/**
			 * Store a bool as the integer 0 or 1. Branches read the slot as an integer, so writing
			 * only one byte would leave the upper bytes of the previous value in the result.
			 * bool を整数の 0 か 1 として格納します。分岐命令はスロットを整数として読むため、
			 * 1バイトだけ書き込むと、以前の値の上位バイトが結果に残ります。
			 */
			void Set(bool const value) { mInteger = value ? 1 : 0; }
		};
		//! 1スロットのバイト数
		static constexpr address_t SlotSize = static_cast<address_t>(sizeof(Buffer));

		//! バイト数を、それを収めるのに必要なスロット数へ切り上げます
		[[nodiscard]] static address_t ToSlotCount(const address_t byteSize);

		std::unique_ptr<Buffer, decltype(&std::free)> mBuffer;

		//! 確保済みのスロット数
		address_t mAllocatedSize = 0;

		//! 使用中のスロット数
		address_t mUsedSize = 0;
	};
}

#include "Stack.inl"
