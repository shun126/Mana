/*!
 * mana (library)
 *
 * @author	Shun Moriya
 * @date	2026-
 */

#pragma once
#include <cstdint>

namespace mana
{
	/**
	 * Integer power, used by the VM and by constant expressions so that both give the same value.
	 * An overflow wraps around like a multiplication in 32 bits. A negative exponent gives the value
	 * truncated toward zero, like an integer division.
	 * 整数のべき乗です。VM と定数式の結果が同じになるように、両方で使います。
	 * 桁あふれは32ビットの乗算と同じく下位32ビットになります。負の指数は、整数の除算と同じく
	 * 0方向へ切り捨てた値になります。
	 * @param[in]	base		Base. It must not be 0 if the exponent is negative / 底。指数が負の場合は0以外
	 * @param[in]	exponent	Exponent / 指数
	 * @return		base to the power of exponent / べき乗した値
	 */
	constexpr int32_t Power(const int32_t base, const int32_t exponent)
	{
		if (exponent < 0)
		{
			if (base == 1)
				return 1;
			if (base == -1)
				return exponent % 2 == 0 ? 1 : -1;
			return 0;
		}

		// 符号付き整数の桁あふれは未定義なので、符号なし整数で計算します
		uint32_t result = 1;
		uint32_t factor = static_cast<uint32_t>(base);
		for (uint32_t rest = static_cast<uint32_t>(exponent); rest != 0; rest >>= 1)
		{
			if (rest & 1)
				result *= factor;
			factor *= factor;
		}
		return static_cast<int32_t>(result);
	}
}
