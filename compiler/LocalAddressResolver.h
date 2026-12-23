/*!
 * mana (compiler)
 *
 * @author	Shun Moriya
 * @date	2016-
 */

#pragma once
#include "../runner/common/Setup.h"
#include "CodeBuffer.h"
#include "SyntaxNode.h"
#include "TypeDescriptor.h"
#include <array>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mana
{
	class CodeGenerator;

	/*
	 * ローカルアドレスを解決します
	 */
	class LocalAddressResolver final : Noncopyable
	{
	public:
		enum class JumpChainStatus : uint8_t
		{
			Switch,
			While,
			Do,
			For,
			Loop,
			Lock,
		};

	public:
		explicit LocalAddressResolver(const std::shared_ptr<CodeBuffer>& codeBuffer);
		~LocalAddressResolver() = default;

		//! ジャンプブロックの開始
		void OpenChain(const JumpChainStatus status);

		//! breakの設定
		int32_t Break(const int32_t newPc);

		//! continueの設定
		int32_t Continue(const int32_t newPc);

		//! continueジャンプブロックの終了
		void CloseContinueOnly();

		//! ジャンプブロックの終了
		void CloseChain();

		//! switchブロックの開始
		void OpenSwitchBlock(const std::shared_ptr<TypeDescriptor>& type);

		//! caseの登録
		void RegisterSwitchCase(const std::shared_ptr<SyntaxNode>& node);

		//! defaultの登録
		void RegisterSwitchDefault();

		//! switchブロックをバイナリーコードに変換
		void ResolveSwitchBlock(const std::shared_ptr<CodeGenerator>& codeGenerator);

		//! switchブロックの終了
		void CloseSwitchBlock(void);

		//! gotoの登録
		void RegisterGoto(const std::shared_ptr<SyntaxNode>& node);

		//! gotoのラベルの登録
		void RegisterLabel(const std::shared_ptr<SyntaxNode>& node);

		//! 関数の終わりで、gotoのジャンプ先を確定します
		void ResolveLabels();

	private:
		/**
		 * Begin a case or default label. The label removes the value of the switch from the stack,
		 * so that the statements can leave the block with break, continue, or return.
		 * case または default のラベルを開始します。switchの値はラベルでスタックから取り除くので、
		 * 続く文は break、continue、return のどれでもブロックを抜けられます。
		 * @return	Address to jump to when the label matches / ラベルに一致した時の移動先アドレス
		 */
		int32_t OpenSwitchLabel();

		/**
		 * Remove the value of the current switch from the stack.
		 * 現在のswitchの値をスタックから取り除きます。
		 */
		void RemoveSwitchValue();

		/**
		 * Get the innermost lock block that contains the current position.
		 * 現在の位置を含む、最も内側の lock ブロックを取得します。
		 * @return	Start address of the block, or -1 outside of lock / ブロックの開始位置。lock の外なら -1
		 */
		int32_t GetCurrentLock() const;

		/**
		 * Position of a goto statement or a label.
		 * goto文またはラベルの位置です。
		 */
		struct LabelPosition
		{
			/**
			 * Node of the statement, for its name and error messages.
			 * 文のノードです。名前とエラーメッセージに使います。
			 */
			std::shared_ptr<SyntaxNode> mNode;

			/**
			 * Address of the branch instruction, or the address that the label refers to.
			 * 分岐命令のアドレス、またはラベルが指すアドレスです。
			 */
			int32_t mAddress;

			/**
			 * Innermost lock block that contains the statement. A goto cannot enter or leave it.
			 * 文を含む最も内側の lock ブロックです。goto で出入りする事はできません。
			 */
			int32_t mLock;
		};

		/**
		 * goto statements of the current function.
		 * 現在の関数のgoto文です。
		 */
		std::vector<LabelPosition> mGotos;

		/**
		 * Labels of the current function. They are visible in the whole function, and they
		 * have a namespace of their own, so that they do not clash with variables.
		 * 現在の関数のラベルです。関数全体から参照でき、変数などの名前とは区別します。
		 */
		std::unordered_map<std::string_view, LabelPosition> mLabels;

		std::shared_ptr<CodeBuffer> mCodeBuffer;
		std::shared_ptr<CodeGenerator> mCodeGenerator;

		static constexpr size_t JumpChainTableSize = 20;		//!< ジャンプチェインテーブルサイズ
		static constexpr size_t JumpSwitchStackSize = 256;		//!< switchの最大ネストレベル

		//! ジャンプチェインテーブル
		struct JumpChainTable
		{
			JumpChainStatus mStatus;			/*!< ジャンプチェインの状態 */
			int32_t mBreakChain;				/*!< breakチェインの位置 */
			int32_t mContinueChain;				/*!< continueチェインの位置 */
			int32_t mStartAddress;				/*!< ブロック開始位置 */
		};
		std::array<JumpChainTable, JumpChainTableSize> mJumpChainTable;
		int32_t mJumpChainTablePointer;			/*!< JumpChainTable の位置 */

		/*! switchブロック内のエントリー */
		struct JumpSwitchEntry
		{
			std::shared_ptr<SyntaxNode> mNode;	/*!< expressionを表す SyntaxNode */
			int32_t mAddress;					/*!< アドレス */
		};

		//! switchブロック内のエントリースタック
		std::vector<JumpSwitchEntry> mJumpSwitchEntryStack;

		//! switchブロックスタック */
		struct JumpSwitchStack
		{
			size_t mFirstEntry;						//!< このswitchブロックの最初のエントリーの位置
			std::shared_ptr<TypeDescriptor> mType;	//!< TypeDescriptor
			int32_t mDefaultAddress;				//!< defaultへのアドレス
		};
		std::array<JumpSwitchStack, JumpSwitchStackSize> mJumpSwitchStack;

		//! switchブロックスタックポインター */
		int32_t mJumpSwitchStackPointer;
	};
}
