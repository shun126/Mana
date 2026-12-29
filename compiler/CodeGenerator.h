/*!
 * mana (compiler)
 *
 * @author	Shun Moriya
 * @date	2017-
 */

#pragma once
#include "../runner/common/Setup.h"
#include "CodeBuffer.h"
#include "DataBuffer.h"
#include "GlobalAddressResolver.h"
#include "GlobalSemanticAnalyzer.h"
#include "LocalAddressResolver.h"
#include "LocalSemanticAnalyzer.h"
#include "SymbolFactory.h"
#include "SyntaxNode.h"
#include "TypeDescriptorFactory.h"
#include <memory>
#include <iosfwd>
#include <string>

namespace mana
{
	/*!
	 * コード生成クラス
	 */
	class CodeGenerator final : Noncopyable, public std::enable_shared_from_this<CodeGenerator>
	{
	public:
		CodeGenerator() = delete;
		explicit CodeGenerator(
			const std::shared_ptr<CodeBuffer>& codeBuffer,
			const std::shared_ptr<DataBuffer>& dataBuffer,
			const std::shared_ptr<GlobalSemanticAnalyzer>& globalSemanticAnalyzer,
			const std::shared_ptr<LocalSemanticAnalyzer>& localSemanticAnalyzer,
			const std::shared_ptr<SymbolFactory>& symbolFactory,
			const std::shared_ptr<TypeDescriptorFactory>& typeDescriptorFactory);

		/*!
		 * ノードを辿りながら中間言語に翻訳します
		 * @param	node			ノード
		 * @param	enableLoad		trueならばload命令は有効、falseならばload命令は無効
		 */
		void GenerateCode(std::shared_ptr<SyntaxNode> node, const int32_t enableLoad);

		/*!
		 * ノードを巡りながら指揮を中間言語に翻訳します
		 */
		void Expression(const std::shared_ptr<SyntaxNode>& tree, const int32_t enableAssign);

		/**
		 * Emit an instruction that compares two Struct or string values on the stack by their contents.
		 * スタック上の2つのStructまたはstringの値を、内容で比較する命令を出力します。
		 * @param	code	CompareEqualData or CompareNotEqualData
		 * @param	type	Type of the values / 値の型
		 */
		void AddCompareData(const IntermediateLanguage code, const std::shared_ptr<TypeDescriptor>& type) const;

		/*!
		 * グローバルアドレスを解決する
		 */
		const std::shared_ptr<GlobalAddressResolver>& GetGlobalAddressResolver();

		/*!
		 * ローカルアドレスを解決する
		 */
		const std::shared_ptr<LocalAddressResolver>& GetLocalAddressResolver();

		void Dump(std::ostream& output) const;

	private:
		void ResolveLoad(const std::shared_ptr<SyntaxNode>& node) const;
		void ResolveStore(const std::shared_ptr<SyntaxNode>& node) const;
		void Return(const std::shared_ptr<Symbol>& function, const std::shared_ptr<SyntaxNode>& tree);
		int32_t Argument(int32_t count, const std::shared_ptr<Symbol>& param, std::shared_ptr<SyntaxNode> arg);
		static int32_t CallArgumentSize(int32_t address, const std::shared_ptr<Symbol>& param, std::shared_ptr<SyntaxNode> arg);
		int32_t CallArgument(int32_t address, const std::shared_ptr<Symbol>& param, std::shared_ptr<SyntaxNode> arg);
		void Call(const std::shared_ptr<SyntaxNode>& node);
		void CallNativeFunction(const std::shared_ptr<Symbol>& symbol, const std::shared_ptr<SyntaxNode>& argument, const std::string_view& externalName, const std::shared_ptr<SyntaxNode>& thisPointer);
		int32_t CallPrintGenerateArgument(int32_t argc, const std::shared_ptr<SyntaxNode>& node);
		void CallPrint(const std::shared_ptr<SyntaxNode>& node);

		/**
		 * Append one code of DataLayout for every element of a type, including padding.
		 * 型の要素ごとに DataLayout の記号を1つずつ追加します。詰め物も含みます。
		 * @param	codes	Codes without repeat counts / 繰り返し回数を付けない記号の並び
		 * @param	type	Type of the value / 値の型
		 */
		static void AppendDataLayout(std::string& codes, const std::shared_ptr<TypeDescriptor>& type);

		/**
		 * Emit an instruction that removes an unused value of the given type from the stack.
		 * 使われない値をスタックから取り除く命令を出力します。
		 * @param	type	Type of the value / 値の型
		 */
		void DiscardValue(const std::shared_ptr<TypeDescriptor>& type) const;

		/**
		 * Emit an instruction that duplicates the value of the given type at the top of the stack.
		 * スタックの一番上にある、指定した型の値を複製する命令を出力します。
		 * @param	type	Type of the value / 値の型
		 */
		void DuplicateValue(const std::shared_ptr<TypeDescriptor>& type) const;

		/**
		 * Whether an Assign node was made from a compound assignment, ++ or --.
		 * Assign ノードが、複合代入、++、-- から作られたものかを調べます。
		 */
		[[nodiscard]] static bool IsCompoundAssign(const std::shared_ptr<SyntaxNode>& assign);

		/**
		 * Whether finding the address of an assignment target evaluates a subscript that is not a constant.
		 * 代入先のアドレスを求める時に、定数ではない添字を評価するかを調べます。
		 */
		[[nodiscard]] static bool HasVariableSubscript(const std::shared_ptr<SyntaxNode>& target);

		/**
		 * Generate an assignment, and leave its value on the stack if it is used.
		 * 代入を生成します。値が使われる場合は、スタックに残します。
		 * @param	node		Assign node / Assign ノード
		 * @param	valueId		Assign to leave nothing, PostfixValue for the value before the assignment,
		 *						AssignValue or CompoundAssignValue for the stored value
		 *						何も残さないなら Assign、代入前の値なら PostfixValue、格納した値なら
		 *						AssignValue か CompoundAssignValue
		 */
		void Assign(const std::shared_ptr<SyntaxNode>& node, const SyntaxNode::Id valueId);

		static void ConditionCheck(const std::shared_ptr<SyntaxNode>& tree);
		address_t ConditionCore(const std::shared_ptr<SyntaxNode>& tree);
		address_t Condition(const std::shared_ptr<SyntaxNode>& tree, const bool match);
		void GenerateConstantInteger(const TypeDescriptor::Id typeId, const int32_t value) const;
		void GenerateConstantFloat(const TypeDescriptor::Id typeId, const float value) const;

	private:
		std::shared_ptr<CodeBuffer> mCodeBuffer;
		std::shared_ptr<DataBuffer> mDataBuffer;
		std::shared_ptr<GlobalAddressResolver> mGlobalAddressResolver;
		std::shared_ptr<GlobalSemanticAnalyzer> mGlobalSemanticAnalyzer;
		std::shared_ptr<LocalAddressResolver> mLocalAddressResolver;
		std::shared_ptr<LocalSemanticAnalyzer> mLocalSemanticAnalyzer;
		std::shared_ptr<StringPool> mStringPool;
		std::shared_ptr<SymbolFactory> mSymbolFactory;
		std::shared_ptr<TypeDescriptorFactory> mTypeDescriptorFactory;

		std::shared_ptr<Symbol> mActorSymbolEntryPointer;
		std::shared_ptr<Symbol> mFunctionSymbolEntryPointer;

		//! true while the address of a compound assignment target is on the stack, until CompoundTarget reads it
		//! 複合代入の代入先のアドレスがスタックにあり、CompoundTarget がまだ読み出していない間だけ true です
		bool mCompoundTargetAddressIsReady = false;
	};
}
