# 演算子

Mana で使用できる主な演算子をまとめます。

## 算術演算子

| 演算子 | 意味 |
| --- | --- |
| `+` | 加算 |
| `-` | 減算 |
| `*` | 乗算 |
| `/` | 除算 |
| `%` | 剰余 |
| `**` | べき乗 |

例:

```mana
int a = 10 + 2;
int b = 10 % 3;
```

## 比較演算子

| 演算子 | 意味 |
| --- | --- |
| `==` | 等しい |
| `!=` | 等しくない |
| `<` | より小さい |
| `<=` | 以下 |
| `>` | より大きい |
| `>=` | 以上 |

## 論理演算子

| 演算子 | 意味 |
| --- | --- |
| `&&` | 論理 AND |
| `||` | 論理 OR |
| `!` | 論理 NOT |

```mana
if (enabled && visible)
{
}
```

## ビット演算子

| 演算子 | 意味 |
| --- | --- |
| `&` | AND |
| `|` | OR |
| `^` | XOR |
| `~` | NOT |
| `<<` | 左シフト |
| `>>` | 右シフト |

## 代入演算子

```text
=
+=  -=  *=  /=  %=
&=  |=  ^=
<<= >>=
```

例:

```mana
count += 1;
flags |= 0x10;
```

## インクリメント / デクリメント

現行文法では、前置形式と後置形式の両方を記述できます。

```mana
++count;
--count;
count++;
count--;
```

## 条件演算子

```mana
condition ? trueValue : falseValue
```

例:

```mana
int sign = value >= 0 ? 1 : -1;
```

## `sizeof`

現行文法の `sizeof` は、型を括弧で指定します。

```mana
sizeof(int)
sizeof(Position)
```

任意の式を渡す構文ではありません。

結果は、型のサイズをバイト単位で表す `int` です。定数式なので、`const` の初期値や、それを通じて配列サイズにも使えます。

```mana
const int kPositionSize = sizeof(Position);
```

`string` と `Actor` のサイズはポインタのサイズなので、実行環境によって変わります。`void` はサイズを持たないため、エラーになります。

## Action 参照演算子 `->`

`->` は Actor の Action を参照するための Mana 固有の演算子です。

```mana
Enemy->think()
```

```mana
request(10, Enemy->think());
```

C/C++ のポインタメンバーアクセスとは意味が異なります。

## namespace 修飾 `::`

`::` は namespace を含む名前を修飾します。

```mana
Game::AI::Enemy
```

Action まで指定する場合は組み合わせます。

```mana
Game::AI::Enemy->think()
```

## 主な優先順位

代入演算子を除く代表的な式について、現在の Parser では概ね次の順に結合が強くなります。

```text
?:
&& ||
== !=
< <= > >=
| ^
&
<< >>
+ -
* / %
**
sizeof
! ~
単項 + -
++ --
```

特に `&&` と `||` は現在の Parser では同じ優先順位として宣言されています。

意図を明確にしたい場合は、優先順位だけに頼らず括弧を使用してください。

```mana
if ((a || b) && c)
{
}
```

## 関連項目

- [式](./reference-expressions.md)
- [文](./reference-statements.md)
