/*!
 * mana (library)
 *
 * @author	Shun Moriya
 * @date	2026-
 */

#pragma once
#include "common/Setup.h"
#include <cstdlib>
#include <memory>
#include <vector>

namespace mana
{
	/**
	 * Stack of function and action frames whose addresses never move while a frame is alive.
	 * Scripts keep raw addresses of local variables (for example `this` of a Struct), so growing
	 * must add a new segment instead of reallocating the memory that is already in use.
	 * 生存中のフレームのアドレスが変わらない、関数とアクションのフレーム用スタックです。
	 * スクリプトはローカル変数の生アドレス（Structの `this` など）を保持するため、拡張時は
	 * 使用中のメモリを再確保せず、新しいセグメントを追加します。
	 */
	class FrameBuffer final : Noncopyable
	{
	public:
		/**
		 * Create an empty buffer. No memory is secured until the first Allocate().
		 * 空のバッファを作ります。最初の Allocate() までメモリを確保しません。
		 */
		FrameBuffer() = default;
		FrameBuffer(const FrameBuffer&) = delete;
		FrameBuffer(FrameBuffer&&) noexcept = delete;
		FrameBuffer& operator=(const FrameBuffer&) = delete;
		FrameBuffer& operator=(FrameBuffer&&) noexcept = delete;
		~FrameBuffer() = default;

		/**
		 * Discard every frame. The segments are kept for reuse.
		 * すべてのフレームを破棄します。セグメントは再利用のために残します。
		 */
		void Clear();

		/**
		 * Push one zero-filled frame. A frame is always contiguous, and existing frames do not move.
		 * ゼロで初期化したフレームを1つ積みます。1つのフレームは必ず連続し、既存のフレームは移動しません。
		 * @param[in]	size	Frame size in bytes / フレームのバイト数
		 */
		void Allocate(const address_t size);

		/**
		 * Pop the frame pushed last. Pass the same size as Allocate().
		 * 最後に積んだフレームを取り除きます。Allocate() と同じサイズを渡してください。
		 * @param[in]	size	Frame size in bytes / フレームのバイト数
		 */
		void Release(const address_t size);

		/**
		 * Get an address inside the current frame, counted back from its end.
		 * The address is valid until that frame is released. It cannot reach a caller's frame.
		 * 現在のフレーム内のアドレスを、末尾からの距離で取得します。
		 * アドレスはそのフレームが解放されるまで有効です。呼び出し元のフレームは参照できません。
		 * @tparam		T		Type of the value / 値の型
		 * @param[in]	index	Distance from the end in bytes / 末尾からのバイト数
		 * @return		Address of the specified location / 指定位置のアドレス
		 */
		template<typename T>
		[[nodiscard]] T* GetAddressFromBottom(const address_t index) const;

		/**
		 * Get the total size of all frames. Interrupts save it as the frame pointer.
		 * 全フレームの合計サイズを取得します。割り込みはこの値をフレームポインタとして保存します。
		 * @return		Total size in bytes / 合計バイト数
		 */
		[[nodiscard]] address_t GetSize() const;

		/**
		 * Discard frames until the total size returns to a value obtained from GetSize().
		 * Only a frame boundary may be specified, and the buffer never grows here.
		 * GetSize() で得た合計サイズに戻るまでフレームを破棄します。
		 * 指定できるのはフレームの境界だけです。この関数でバッファが伸びることはありません。
		 * @param[in]	size	Total size in bytes / 合計バイト数
		 */
		void SetSize(const address_t size);

	private:
		/**
		 * Memory block that holds one or more whole frames.
		 * 1つ以上のフレームを丸ごと収めるメモリブロックです。
		 */
		struct Segment final
		{
			/**
			 * Memory of the segment. It is never reallocated.
			 * セグメントのメモリです。再確保はしません。
			 */
			std::unique_ptr<void, decltype(&std::free)> mMemory{ nullptr, std::free };

			/**
			 * Total frame size at the moment this segment came into use.
			 * このセグメントを使い始めた時点の、全フレームの合計サイズです。
			 */
			address_t mBase = 0;

			/**
			 * Size of the memory in bytes.
			 * メモリのバイト数です。
			 */
			address_t mCapacity = 0;
		};

		/**
		 * Make the next segment current, creating it when it is missing or too small.
		 * 次のセグメントへ切り替えます。存在しないか小さすぎる場合は新しく作ります。
		 * @param[in]	size	Size the segment must hold / セグメントに必要なバイト数
		 */
		void OpenSegment(const address_t size);

		/**
		 * Capacity of the first segment. Small, because every Actor owns a FrameBuffer.
		 * 最初のセグメントの容量です。Actorごとに FrameBuffer を持つため小さくしています。
		 */
		static constexpr address_t MinimumCapacity = 256;

		/**
		 * Upper limit of the capacity growth. A larger frame gets a segment of its own size.
		 * 容量を倍増させる上限です。これより大きいフレームには、そのサイズのセグメントを割り当てます。
		 */
		static constexpr address_t MaximumGrowth = 64 * 1024;

		/**
		 * All segments. Those after the current one are free and kept for reuse.
		 * すべてのセグメントです。現在のセグメントより後ろは未使用で、再利用のために残しています。
		 */
		std::vector<Segment> mSegments;

		/**
		 * Number of segments in use. The current segment is mSegments[mActiveCount - 1].
		 * 使用中のセグメント数です。現在のセグメントは mSegments[mActiveCount - 1] です。
		 */
		std::size_t mActiveCount = 0;

		/**
		 * Total size of all frames in bytes.
		 * 全フレームの合計バイト数です。
		 */
		address_t mUsedSize = 0;
	};
}

#include "FrameBuffer.inl"
