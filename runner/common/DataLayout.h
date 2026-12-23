/*!
 * mana (library)
 *
 * @author	Shun Moriya
 * @date	2026-
 */

#pragma once
#include "Setup.h"

namespace mana
{
	/**
	 * Compare Struct values member by member, using a layout string written by the compiler.
	 * A layout is a sequence of codes, each with an optional repeat count: "3f" for vec3, and
	 * "ib3xf" for { int; bool; float; }. Padding is never compared.
	 * コンパイラが書き出したレイアウト文字列を使って、Structの値をメンバーごとに比較します。
	 * レイアウトは記号の並びで、記号の前に繰り返し回数を付けられます。vec3 は "3f"、
	 * { int; bool; float; } は "ib3xf" です。詰め物のバイトは比較しません。
	 */
	class DataLayout final
	{
	public:
		/**
		 * Padding, one byte.
		 * 詰め物です。1バイトです。
		 */
		static constexpr char Padding = 'x';

		/**
		 * One-byte integer, such as bool.
		 * bool など、1バイトの整数です。
		 */
		static constexpr char Int8 = 'b';

		/**
		 * Two-byte integer.
		 * 2バイトの整数です。
		 */
		static constexpr char Int16 = 'h';

		/**
		 * Mana int.
		 * Mana の int です。
		 */
		static constexpr char Int = 'i';

		/**
		 * Mana float. 0.0 equals -0.0, and NaN does not equal itself.
		 * Mana の float です。0.0 と -0.0 は等しく、NaN は自分自身とも等しくありません。
		 */
		static constexpr char Float = 'f';

		/**
		 * Pointer compared by address, such as an Actor.
		 * Actor など、アドレスで比較するポインタです。
		 */
		static constexpr char Pointer = 'P';

		/**
		 * String compared by its text.
		 * 内容で比較する文字列です。
		 */
		static constexpr char String = 'z';

		DataLayout() = delete;

		/**
		 * Get the size of a value that has the given layout.
		 * 指定したレイアウトを持つ値の大きさを取得します。
		 * @param[in]	layout	Layout string / レイアウト文字列
		 * @return		Size in bytes / バイト数
		 */
		[[nodiscard]] static address_t GetSize(const char* layout);

		/**
		 * Compare two values that have the same layout.
		 * 同じレイアウトを持つ2つの値を比較します。
		 * @param[in]	layout	Layout string / レイアウト文字列
		 * @param[in]	left	First value / 1つ目の値
		 * @param[in]	right	Second value / 2つ目の値
		 * @return		True if every member is equal / すべてのメンバーが等しければ true
		 */
		[[nodiscard]] static bool IsEqual(const char* layout, const void* left, const void* right);

	private:
		/**
		 * Read one code and its repeat count, and advance the layout.
		 * 記号と繰り返し回数を1つ読み、レイアウトを進めます。
		 * @param[in,out]	layout	Current position / 現在の位置
		 * @param[out]		count	Repeat count, 1 if omitted / 繰り返し回数。省略時は1
		 * @return			Code / 記号
		 */
		static char Next(const char*& layout, address_t& count);

		/**
		 * Get the size of one element.
		 * 1要素の大きさを取得します。
		 * @param[in]	code	Code / 記号
		 * @return		Size in bytes / バイト数
		 */
		[[nodiscard]] static address_t GetElementSize(const char code);
	};
}

#include "DataLayout.inl"
