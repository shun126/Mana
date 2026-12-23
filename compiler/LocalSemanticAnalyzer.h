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
		struct UsingScope
		{
			std::vector<std::string_view> namespacePaths;
			std::unordered_map<std::string_view, std::string_view> symbolAliases;
		};

		[[nodiscard]] std::string_view JoinQualifiedName(const std::string_view& left, const std::string_view& right) const;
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
