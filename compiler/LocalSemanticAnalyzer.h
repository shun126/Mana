/*!
 * mana (compiler)
 *
 * @author	Shun Moriya
 * @date	2017-
 */

#pragma once
#include "SemanticAnalyzer.h"
#include "SymbolFactory.h"
#include "SyntaxNode.h"
#include "TypeDescriptor.h"
#include <unordered_map>
#include <vector>

namespace mana
{
	class NamespaceRegistry;

	/*
	 * アクションや関数などローカルな範囲の文法を解析します
	 */
	class LocalSemanticAnalyzer final : public SemanticAnalyzer
	{
	public:
		LocalSemanticAnalyzer(
			const std::shared_ptr<SymbolFactory>& symbolFactory,
			const std::shared_ptr<TypeDescriptorFactory>& typeDescriptorFactory,
			const std::shared_ptr<StringPool>& stringPool,
			const std::shared_ptr<NamespaceRegistry>& namespaceRegistry
		);
		~LocalSemanticAnalyzer() override = default;

		void BeginNamespaceScope(const std::string_view& name);
		void EndNamespaceScope();

		void PostResolverResolve(std::shared_ptr<SyntaxNode> node);

	private:
		[[nodiscard]] std::string_view GetCurrentNamespace() const;
		[[nodiscard]] bool IsQualifiedName(const std::string_view& name) const;
		[[nodiscard]] std::string_view GetLastSegment(const std::string_view& name) const;
		[[nodiscard]] bool IsActorSymbol(const std::string_view& name) const;
		[[nodiscard]] bool IsTypeSymbol(const std::string_view& name) const;
		[[nodiscard]] std::string_view ResolveAlias(const std::string_view& name) const;
		[[nodiscard]] std::string_view ResolveTypeName(const std::string_view& name) const;
		[[nodiscard]] std::string_view ResolveSymbolName(const std::string_view& name) const;
		void ResolveTypeDescriptionScoped(const std::shared_ptr<SyntaxNode>& node);
		void RejectActorTypeName(const std::shared_ptr<SyntaxNode>& node);
		void ResolveVariableDescription(const std::shared_ptr<SyntaxNode>& node, const Symbol::MemoryTypeId memoryTypeId, const bool isStaticVariable);
		std::string_view ResolveConstSymbolName(const std::string_view& name) const;
		void ResolveConstExpressionSymbols(const std::shared_ptr<SyntaxNode>& node);

		/**
		 * Resolve a name used without `this.` in a Struct member function.
		 * Local variables and parameters come first, then the members of the Struct, then global names.
		 * Structのメンバー関数で `this.` を付けずに使われた名前を解決します。
		 * ローカル変数と引数、Structのメンバー、グローバルな名前の順に優先します。
		 * @param	node	Identifier or function call / 識別子または関数呼び出し
		 */
		void ResolveImplicitThis(const std::shared_ptr<SyntaxNode>& node);

		void EnterNamespace(const std::string_view& name);
		void ExitNamespace();
		void ResolveUsingDeclaration(const std::shared_ptr<SyntaxNode>& node);
		void ResolveActionReference(const std::shared_ptr<SyntaxNode>& node, const std::string_view& actionName);
		static bool HasAction(const std::shared_ptr<Symbol>& actorSymbol, const std::string_view& actionName);

		static bool GetNodeType(TypeDescriptor::Id* t1, TypeDescriptor::Id* t2, const std::shared_ptr<const SyntaxNode>& node);
		void AutoCast(const std::shared_ptr<SyntaxNode>& node);

		/**
		 * Report an error unless the priority of request, await, awaitStart, join or rollback is an integer.
		 * The VM reads the value as an integer, whatever its type is.
		 * request、await、awaitStart、join、rollback の Priority が整数でなければ、エラーを報告します。
		 * VM は型に関わらず、値を整数として読み取ります。
		 * @param	node	Priority / Priority の式
		 */
		void CheckPriorityType(const std::shared_ptr<SyntaxNode>& node) const;

		/**
		 * Get the variable that a chain of `.` and `[]` starts from.
		 * `.` と `[]` の連なりの先頭にある変数を取得します。
		 * @return	Identifier node, or nullptr if the chain does not start from a name
		 *			Identifier ノード。名前から始まっていない場合は nullptr
		 */
		[[nodiscard]] static std::shared_ptr<SyntaxNode> GetVariable(const std::shared_ptr<SyntaxNode>& node);

		/**
		 * Report an error if the left side of `.` or `[]` has no address, such as the return value of a
		 * function. The generated code would use the value itself as an address.
		 * `.` や `[]` の左側が、関数の戻り値のようにアドレスを持たなければ、エラーを報告します。
		 * 生成したコードは、値そのものをアドレスとして使ってしまうためです。
		 */
		static void CheckMemberOwner(const std::shared_ptr<SyntaxNode>& node);

		/**
		 * Whether a resolved node is a variable, or a member or an element of one.
		 * 解決済みのノードが、変数、またはそのメンバーや要素かどうかを調べます。
		 * @param	node	Left side of an assignment / 代入の左辺
		 * @return	true if a value can be stored / 値を格納できるなら true
		 */
		[[nodiscard]] static bool IsAssignable(const std::shared_ptr<SyntaxNode>& node);

		/**
		 * Check that the case labels of a switch can be compared with its value.
		 * Integer labels of a float value are converted to float.
		 * switch の値と case のラベルを比較できるか確かめます。
		 * 値が float の場合、整数のラベルは float に変換します。
		 */
		void ResolveSwitchLabels(const std::shared_ptr<SyntaxNode>& node);

		std::vector<std::string_view> mNamespaceStack;
		std::vector<UsingScope> mUsingScopes;
		std::shared_ptr<NamespaceRegistry> mNamespaceRegistry;
	};
}
