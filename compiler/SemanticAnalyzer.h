/*!
 * mana (compiler)
 *
 * @author	Shun Moriya
 * @date	2017-
 */

#pragma once
#include "../runner/common/Setup.h"
#include "Symbol.h"
#include "SymbolFactory.h"
#include "SyntaxNode.h"
#include "TypeDescriptor.h"
#include <functional>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mana
{
	class StringPool;

	class SemanticAnalyzer : Noncopyable
	{
	public:
		explicit SemanticAnalyzer(
			const std::shared_ptr<SymbolFactory>& symbolFactory,
			const std::shared_ptr<TypeDescriptorFactory>& typeDescriptorFactory,
			const std::shared_ptr<StringPool>& stringPool);

		virtual ~SemanticAnalyzer() = default;

		static void SetCurrentFileInformation(const std::shared_ptr<SyntaxNode>& node);
			
		/*!
		 * Lookupを呼び出しSymbolを検索してNodeに設定します
		 * @param	node	Identifierノード
		 */
		bool SearchSymbolFromName(const std::shared_ptr<SyntaxNode>& node);
			
		/*!
		 * nodeに登録されたtypeが無ければシンボルを検索してそのtypeをnodeに設定します
		 * @param[in]	node	TypeDescriptionノード
		 */
		void ResolveTypeDescription(const std::shared_ptr<SyntaxNode>& node);

		/*!
		 * type_create_arrayを使って配列の型をnewします
		 * @param[in]	node	VariableSizeノード
		 * @return		配列type_description
		 */
		std::shared_ptr<TypeDescriptor> ResolveVariableSize(const std::shared_ptr<SyntaxNode>& node);

		/*!
		 * Symbol::CreateVariableを呼び出し
		 * Symbolをnewしてnodeに設定します
		 * @param[in]	node				Declaratorノード
		 * @param[in]	isStaticVariable	静的変数
		 */
		void ResolveDeclarator(const std::shared_ptr<SyntaxNode>& node, const bool isStaticVariable);

		/*!
		 * 両辺のTypeDescriptionとDeclaratorを解決して
		 * SymbolFactory::AllocateMemoryを使ってメモリを割り当てます
		 * @param[in]	node				DeclareVariableノード
		 * @param[in]	memoryTypeId		メモリタイプ
		 * @param[in]	isStaticVariable	静的変数
		 */
		void ResolveVariableDescription(const std::shared_ptr<SyntaxNode>& node, const Symbol::MemoryTypeId memoryTypeId, const bool isStaticVariable);

		/*!
		 * 子ノードから型を継承する
		 * @param[in]	node	ノード
		 */
		static void ResolveTypeFromChildNode(const std::shared_ptr<SyntaxNode>& node);

	protected:
		struct ConstValue
		{
			std::shared_ptr<TypeDescriptor> type;
			int32_t intValue = 0;
			float floatValue = 0.0f;
			std::string_view stringValue;
		};

		/**
		 * Names that using declarations add to a namespace.
		 * using宣言によって名前空間に加わる名前です。
		 */
		struct UsingScope
		{
			std::vector<std::string_view> namespacePaths;
			std::unordered_map<std::string_view, std::string_view> symbolAliases;
		};

		/**
		 * Join two parts of a name with "::".
		 * 名前の2つの部分を "::" で連結します。
		 */
		[[nodiscard]] std::string_view JoinQualifiedName(const std::string_view& left, const std::string_view& right) const;

		/**
		 * Search the current namespace, and then the enclosing ones from the inside out.
		 * 現在の名前空間から、それを囲む名前空間へ、内側から順に検索します。
		 * @param	name				Unqualified name / 修飾していない名前
		 * @param	currentNamespace	Full name of the current namespace / 現在の名前空間の完全修飾名
		 * @param	exists				Whether a full name can be used / 完全修飾名を使用できるか
		 * @return	Full name, or an empty string if there is none / 完全修飾名。無ければ空文字列
		 */
		[[nodiscard]] std::string_view FindInNamespaces(const std::string_view& name, const std::string_view& currentNamespace, const std::function<bool(const std::string_view&)>& exists) const;

		/**
		 * Resolve the name of a variable, a function, a constant, or an actor in an expression.
		 * The first match is used: local names, the current namespace, enclosing namespaces from the
		 * inside out, global names, and names from using declarations.
		 * 式の中の変数、関数、定数、アクターの名前を解決します。
		 * ローカルな名前、現在の名前空間、それを囲む名前空間（内側から順）、グローバルな名前、
		 * using宣言による名前の順に、最初に見つかった物を使います。
		 * @param	name				Name in the source code / ソースコードに書かれた名前
		 * @param	currentNamespace	Full name of the current namespace / 現在の名前空間の完全修飾名
		 * @param	usingScopes			Using declarations of the open namespaces / 開いている名前空間のusing宣言
		 * @param	kind				Kind of the name for error messages / エラーメッセージに使う名前の種類
		 * @return	Resolved name, or the original one if there is none / 解決した名前。無ければ元の名前
		 */
		[[nodiscard]] std::string_view ResolveScopedName(const std::string_view& name, const std::string_view& currentNamespace, const std::vector<UsingScope>& usingScopes, const std::string_view& kind) const;

		[[nodiscard]] std::shared_ptr<Symbol> Lookup(const std::string_view name) const;
		bool EvaluateConstExpression(const std::shared_ptr<SyntaxNode>& node, ConstValue& value);

		/**
		 * Give a sizeof node its value. The type in the left node must have been resolved.
		 * sizeofノードに値を設定します。左ノードの型は解決済みである必要があります。
		 * @param	node	sizeof node / sizeofノード
		 * @return	False if the type has no size / 型がサイズを持たない場合は false
		 */
		bool ResolveSizeof(const std::shared_ptr<SyntaxNode>& node);

		bool IsConstTypeCompatible(const std::shared_ptr<TypeDescriptor>& declaredType, const std::shared_ptr<TypeDescriptor>& expressionType) const;
		std::shared_ptr<Symbol> CreateConstSymbol(const std::string_view name, const std::shared_ptr<TypeDescriptor>& declaredType, const ConstValue& value);

		const std::shared_ptr<SymbolFactory>& GetSymbolFactory() const;
		const std::shared_ptr<StringPool>& GetStringPool() const;
		const std::shared_ptr<TypeDescriptorFactory>& GetTypeDescriptorFactory() const;

	private:
		std::shared_ptr<SymbolFactory> mSymbolFactory;
		std::shared_ptr<StringPool> mStringPool;
		std::shared_ptr<TypeDescriptorFactory> mTypeDescriptorFactory;
	};
}
