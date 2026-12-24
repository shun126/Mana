/*!
 * mana (compiler)
 *
 * @author	Shun Moriya
 * @date	2017-
 */

#include "CodeGenerator.h"
#include "ErrorHandler.h"
#include "IntermediateLanguage.h"
#include "Symbol.h"
#include "TypeDescriptor.h"
#include "../runner/common/DataLayout.h"
#include <algorithm>
#include <ostream>
#include <string>
#include <vector>

namespace mana
{
	CodeGenerator::CodeGenerator(
		const std::shared_ptr<CodeBuffer>& codeBuffer,
		const std::shared_ptr<DataBuffer>& dataBuffer,
		const std::shared_ptr<GlobalSemanticAnalyzer>& globalSemanticAnalyzer,
		const std::shared_ptr<LocalSemanticAnalyzer>& localSemanticAnalyzer,
		const std::shared_ptr<SymbolFactory>& symbolFactory,
		const std::shared_ptr<TypeDescriptorFactory>& typeDescriptorFactory)
		: mCodeBuffer(codeBuffer)
		, mDataBuffer(dataBuffer)
		, mGlobalAddressResolver(std::make_shared<GlobalAddressResolver>(mCodeBuffer))
		, mGlobalSemanticAnalyzer(globalSemanticAnalyzer)
		, mLocalAddressResolver(std::make_shared<LocalAddressResolver>(mCodeBuffer))
		, mLocalSemanticAnalyzer(localSemanticAnalyzer)
		, mSymbolFactory(symbolFactory)
		, mTypeDescriptorFactory(typeDescriptorFactory)
	{
	}

	////////////////////////////////////////////////////////////////////////////////
	// 以下は シンボルを解決しつつコードを出力する 関数郡
	////////////////////////////////////////////////////////////////////////////////
	/*!
	 * スタックにあるアドレスからデータを読み込む命令を出力する
	 */
	void CodeGenerator::ResolveLoad(const std::shared_ptr<SyntaxNode>& node) const
	{
		//	register_entity* register_entity;

		MANA_ASSERT(node);
		MANA_ASSERT(node->GetTypeDescriptor());
#if 0
		/* TODO: レジスタ割り当てテスト */
		register_entity = register_allocate(node->GetSymbol(), node->GetSymbol()->address);
		if (register_entity == nullptr)
		{
			register_entity* register_entity = register_allocate(node->GetSymbol(), node->GetSymbol()->address);
			if (register_entity == nullptr)
			{
				/* 割り当てるレジスタが無い場合はspillを行う */
			}
			/* レジスタに空きがある、または既に割り当て済みの場合 */
		}
#endif
		switch (node->GetTypeDescriptor()->GetId())
		{
		case TypeDescriptor::Id::Char:
			mCodeBuffer->AddOpecode(IntermediateLanguage::LoadChar);
			break;

		case TypeDescriptor::Id::Short:
			mCodeBuffer->AddOpecode(IntermediateLanguage::LoadShort);
			break;

		case TypeDescriptor::Id::Bool:
			mCodeBuffer->AddOpecode(IntermediateLanguage::LoadChar);
			break;

		case TypeDescriptor::Id::Int:
			mCodeBuffer->AddOpecode(IntermediateLanguage::LoadInteger);
			break;

		case TypeDescriptor::Id::Float:
			mCodeBuffer->AddOpecode(IntermediateLanguage::LoadFloat);
			break;

		case TypeDescriptor::Id::Reference:
			mCodeBuffer->AddOpecode(IntermediateLanguage::LoadReference);
			break;

		case TypeDescriptor::Id::Actor:
			if (node->GetTypeDescriptor() == mTypeDescriptorFactory->Get(TypeDescriptor::Id::Actor))
				mCodeBuffer->AddOpecode(IntermediateLanguage::LoadReference);
			else
				mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::PushActor, mDataBuffer->Set(node->GetTypeDescriptor()->GetName()));
			break;

		case TypeDescriptor::Id::Array:
		case TypeDescriptor::Id::Struct:
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::LoadData, node->GetTypeDescriptor()->GetMemorySize());
			break;

		default:
			MANA_BUG("illegal data GetTypeDescriptor()");
		}
	}

	/*!
	 * スタックにあるアドレスへデータを書き込む命令を出力する
	 */
	void CodeGenerator::ResolveStore(const std::shared_ptr<SyntaxNode>& node) const
	{
		MANA_ASSERT(node);
		MANA_ASSERT(node->GetTypeDescriptor());

		switch (node->GetTypeDescriptor()->GetId())
		{
		case TypeDescriptor::Id::Char:
			mCodeBuffer->AddOpecode(IntermediateLanguage::StoreChar);
			break;

		case TypeDescriptor::Id::Short:
			mCodeBuffer->AddOpecode(IntermediateLanguage::StoreShort);
			break;

		case TypeDescriptor::Id::Bool:
			mCodeBuffer->AddOpecode(IntermediateLanguage::StoreChar);
			break;

		case TypeDescriptor::Id::Int:
			mCodeBuffer->AddOpecode(IntermediateLanguage::StoreInteger);
			break;

		case TypeDescriptor::Id::Float:
			mCodeBuffer->AddOpecode(IntermediateLanguage::StoreFloat);
			break;

		case TypeDescriptor::Id::Actor:
		case TypeDescriptor::Id::Reference:
			mCodeBuffer->AddOpecode(IntermediateLanguage::StoreReference);
			break;

		case TypeDescriptor::Id::Array:
		case TypeDescriptor::Id::Struct:
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::StoreData, node->GetTypeDescriptor()->GetMemorySize());
			break;

		default:
			CompileError("illegal type stored");
			break;
		}
	}

	/*!
	 * returnの処理
	 * @param	function	returnが所属する関数のSymbol
	 * @param	tree		return文のSyntaxNode
	 */
	void CodeGenerator::Return(const std::shared_ptr<Symbol>& function, const std::shared_ptr<SyntaxNode>& tree)
	{
		// return 文のノードは常に渡されるため、戻り値の有無は左ノードで判定します
		const bool hasValue = tree != nullptr && tree->GetLeftNode() != nullptr;

		// Error check
		// 関数シンボルが無い場合（アクション）は戻り値を持ちません
		std::shared_ptr<TypeDescriptor> type = function ? function->GetTypeDescriptor() : nullptr;
		if (type == nullptr || type->Is(TypeDescriptor::Id::Void))
		{
			if (hasValue)
				CompileError("meaningless return value specification");
		}
		else if (!hasValue)
		{
			CompileError("missing return value");
		}
		else
		{
			// Auto type cast
			tree->SetLeftNode(tree->GetLeftNode()->Cast(type, mTypeDescriptorFactory));

			// 型の検証
			TypeDescriptor::Compatible(type, tree->GetLeftNode()->GetTypeDescriptor());

			// ノードの評価
			const int32_t inDepth = mSymbolFactory->OpenBlock(false);
			GenerateCode(tree->GetLeftNode(), true);
			const int32_t out_depth = mSymbolFactory->CloseBlock();
			MANA_VERIFY_MESSAGE(
				inDepth == out_depth,
				Concat({ "ブロックの深さが一致しません in:", std::to_string(inDepth), " out:", std::to_string(out_depth) })
			);
		}

		// 関数の最後にジャンプ
		// TODO:SymbolTable側でコード生成できるかも
		mSymbolFactory->SetReturnAddressList(
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch, mSymbolFactory->GetReturnAddressList())
		);

		// 関数を使用したフラグを立てる
		if (function)
			function->SetUsed(true);
	}

	/*!
	 * 関数呼び出し時の引数を出力（再帰呼び出し）
	 * @param	count	引数の番号
	 * @param	param	引数のSymbol
	 * @param	arg		引数のSyntaxNode
	 * @return	引数の数
	 */
	int32_t CodeGenerator::Argument(int32_t count, const std::shared_ptr<Symbol>& param, std::shared_ptr<SyntaxNode> arg)
	{
		if (param && arg)
		{
			if (arg->Is(SyntaxNode::Id::CallArgument))
			{
				count = Argument(count, param->GetNext(), arg->GetRightNode());

				if (arg->GetTypeDescriptor() == nullptr)
				{
					MANA_ASSERT(arg->GetLeftNode());
					if (arg->GetLeftNode()->Is(SyntaxNode::Id::Identifier))
						mGlobalSemanticAnalyzer->SearchSymbolFromName(arg->GetLeftNode());

					// 子ノードから型を継承する
					mGlobalSemanticAnalyzer->ResolveTypeFromChildNode(arg);
				}
			}

			const auto valueNode = arg->Is(SyntaxNode::Id::CallArgument) ? arg->GetLeftNode() : arg;
			const auto& paramType = param->GetTypeDescriptor();
			const auto& valueType = valueNode->GetTypeDescriptor();

			if (paramType && valueType &&
				paramType->Is(TypeDescriptor::Id::Reference) &&
				paramType->GetComponent())
			{
				if (paramType->GetComponent()->Compare(valueType))
				{
					GenerateCode(valueNode, false);
					goto ARGUMENT_COMPLETE;
				}

				if (valueType->Is(TypeDescriptor::Id::Reference) &&
					valueType->GetComponent() &&
					paramType->GetComponent()->Compare(valueType->GetComponent()))
				{
					GenerateCode(valueNode, true);
					goto ARGUMENT_COMPLETE;
				}
			}

			arg = arg->Cast(param->GetTypeDescriptor(), mTypeDescriptorFactory);
			param->GetTypeDescriptor()->Compatible(arg->GetTypeDescriptor());
			GenerateCode(arg->Is(SyntaxNode::Id::CallArgument) ? arg->GetLeftNode() : arg, true);
ARGUMENT_COMPLETE:
			;
		}
		if (arg)
			++count;
		return count;
	}

	/*!
	 * 関数の引数のサイズを調べます
	 * @param	address	アドレス
	 * @param	param	引数のSymbol
	 * @param	arg		引数のSyntaxNode
	 * @return	引数のサイズ
	 */
	int32_t CodeGenerator::CallArgumentSize(int32_t address, const std::shared_ptr<Symbol>& param, std::shared_ptr<SyntaxNode> arg)
	{
		if (param && arg)
		{
			address += CallArgumentSize(address, param->GetNext(), arg->GetRightNode());
			if (address < std::numeric_limits<int16_t>::min() || std::numeric_limits<int16_t>::max() < address)
				throw std::range_error("call argument size");

			if (arg->Is(SyntaxNode::Id::CallArgument))
				arg = arg->GetLeftNode();

			address += Alignment(arg->GetMemorySize(), ToAddress(sizeof(void*)));
		}
		return address;
	}

	/*!
	 * 関数の引数を評価します
	 * @param	address	引数のアドレス
	 * @param	param	引数のSymbol
	 * @param	arg		引数のSyntaxNode
	 * @return	引数のアドレス
	 */
	int32_t CodeGenerator::CallArgument(int32_t address, const std::shared_ptr<Symbol>& param, std::shared_ptr<SyntaxNode> arg)
	{
		if (param && arg)
		{
			address = CallArgument(address, param->GetNext(), arg->GetRightNode());
			if (address < std::numeric_limits<int16_t>::min() || std::numeric_limits<int16_t>::max() < address)
				throw std::range_error("call argument size");

			mCodeBuffer->Add<int16_t>(static_cast<int16_t>(address));

			if (arg->Is(SyntaxNode::Id::CallArgument))
				arg = arg->GetLeftNode();

			address -= Alignment(arg->GetMemorySize(), ToAddress(sizeof(void*)));
		}
		return address;
	}

	/*!
	 * 関数呼び出しのノードを評価します
	 * @param	node	関数呼び出しのSyntaxNode
	 */
	void CodeGenerator::Call(const std::shared_ptr<SyntaxNode>& node)
	{
		const auto& argument = node->GetRightNode();
		if ((node->GetSymbol())->GetClassTypeId() == Symbol::ClassTypeId::NativeFunction)
		{
			CallNativeFunction(node->GetSymbol(), argument, node->GetSymbol()->GetName(), nullptr);
			return;
		}

		const auto argumentDefinitionCount = Argument(0, node->GetSymbol()->GetParameterList(), argument);

		// 引数の最大数をチェック
		if (argumentDefinitionCount < 0 || std::numeric_limits<uint8_t>::max() < argumentDefinitionCount)
		{
			// 256以上の引数は指定できません
			CompileError("Cannot specify more than 256 arguments.");
		}
		// 宣言と引数の数が一致しているかチェック
		else if ((node->GetSymbol())->GetNumberOfParameters() != argumentDefinitionCount)
		{
			// 引数の数が一致しない
			CompileError("unmatched argument.");
		}
		// 外部関数か？
		else
		{
			// for internal function
			const auto address = mCodeBuffer->AddOpecodeAndOperand(
				IntermediateLanguage::BranchSubRoutine,
				node->GetSymbol()->GetAddress()
			);
			mGlobalAddressResolver->AddCallList(
				address + 1,
				node->GetSymbol()
			);
		}
	}

	void CodeGenerator::CallNativeFunction(const std::shared_ptr<Symbol>& symbol, const std::shared_ptr<SyntaxNode>& argument, const std::string_view& externalName, const std::shared_ptr<SyntaxNode>& thisPointer)
	{
		if (thisPointer)
		{
			GenerateCode(thisPointer, false);
		}
		else
		{
			mCodeBuffer->AddOpecode(IntermediateLanguage::PushZeroInteger);
		}

		const auto argumentDefinitionCount = Argument(0, symbol->GetParameterList(), argument);

		if (argumentDefinitionCount < 0 || std::numeric_limits<uint8_t>::max() < argumentDefinitionCount)
		{
			CompileError("Cannot specify more than 256 arguments.");
		}
		else if (symbol->GetNumberOfParameters() != argumentDefinitionCount)
		{
			CompileError("unmatched argument.");
		}
		else
		{
			auto argumentDeclarationCount = CallArgumentSize(0, symbol->GetParameterList(), argument);
			argumentDeclarationCount += static_cast<int32_t>(Alignment(ToAddress(sizeof(void*)), ToAddress(sizeof(void*))));

			const auto functionNameAddress = mDataBuffer->Set(externalName);
			symbol->SetAddress(functionNameAddress);

			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Call, functionNameAddress);
			mCodeBuffer->Add<uint8_t>(symbol->GetTypeDescriptor()->GetId() != TypeDescriptor::Id::Void);
			mCodeBuffer->Add<uint8_t>(static_cast<uint8_t>(argumentDefinitionCount));
			mCodeBuffer->Add<uint8_t>(static_cast<uint8_t>(argumentDeclarationCount));
		}
	}

	int32_t CodeGenerator::CallPrintGenerateArgument(int32_t argc, const std::shared_ptr<SyntaxNode>& node)
	{
		if (node)
		{
			argc = CallPrintGenerateArgument(argc, node->GetRightNode());

			GenerateCode(node->Is(SyntaxNode::Id::CallArgument) ? node->GetLeftNode() : node, true);

			++argc;
		}
		return argc;
	}

	/*!
	 * print文の処理
	 * @param[in]	node	print文のSyntaxNode
	 */
	void CodeGenerator::CallPrint(const std::shared_ptr<SyntaxNode>& node)
	{
		mCodeBuffer->AddOpecodeAndOperand(
			IntermediateLanguage::Print,
			CallPrintGenerateArgument(0, node)
		);
	}

	/*!
	 * 判別式内に代入文があるか調べます
	 * @param	tree	評価式のSyntaxNode
	 */
	void CodeGenerator::ConditionCheck(const std::shared_ptr<SyntaxNode>& tree)
	{
		if (tree == nullptr)
			return;

		switch (tree->GetId())
		{
		case SyntaxNode::Id::AssignValue:
			// `==` の書き間違いを防ぐため、代入した値をそのまま真偽値として使うことはできません
			CompileError("can't assign expression in condition");
			break;

		case SyntaxNode::Id::LogicalAnd:
		case SyntaxNode::Id::LogicalOr:
		case SyntaxNode::Id::LogicalNot:
			ConditionCheck(tree->GetLeftNode());
			ConditionCheck(tree->GetRightNode());
			break;

		default:
			break;
		}
	}

	/*!
	 * 判別式の評価
	 * @param	tree	評価式のSyntaxNode
	 * @return	現在のプログラムアドレス
	 */
	address_t CodeGenerator::ConditionCore(const std::shared_ptr<SyntaxNode>& tree)
	{
		// 判別式内に代入式があるか調べます
		ConditionCheck(tree);

		if (tree)
		{
			if (
				tree->GetTypeDescriptor()->Is(TypeDescriptor::Id::Void) ||
				tree->GetTypeDescriptor()->GetId() > TypeDescriptor::Id::Reference)
			{
				CompileError("illegal type of expression in condition");
			}
			GenerateCode(tree, true);
		}
		return mCodeBuffer->GetSize() - 5;
	}

	/*!
	 * 判別式の評価
	 * @param	tree	評価式のSyntaxNode
	 * @param	match	trueなら一致、falseなら不一致を判定
	 * @return	現在のプログラムアドレス
	 */
	address_t CodeGenerator::Condition(const std::shared_ptr<SyntaxNode>& tree, const bool match)
	{
		//generator_resolve_symbol(tree);
		//generator_automatic_cast(tree);

		/* 判別式の評価 */
		const int32_t inDepth = mSymbolFactory->OpenBlock(false);
		ConditionCore(tree);
		const int32_t out_depth = mSymbolFactory->CloseBlock();
		MANA_VERIFY_MESSAGE(
			inDepth == out_depth,
			Concat({ "ブロックの深さが一致しません in:", std::to_string(inDepth), " out:", std::to_string(out_depth) })
		);

		return mCodeBuffer->AddOpecodeAndOperand(match ? IntermediateLanguage::BranchEqual : IntermediateLanguage::BranchNotEqual);
	}

	void CodeGenerator::GenerateConstantInteger(const TypeDescriptor::Id typeId, const int32_t value) const
	{
		switch (typeId)
		{
		case TypeDescriptor::Id::Char:
			if (value == 0)
			{
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushZeroInteger);
			}
			else {
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushChar);
				mCodeBuffer->Add(static_cast<int8_t>(value));
			}
			break;

		case TypeDescriptor::Id::Short:
			if (value == 0)
			{
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushZeroInteger);
			}
			else {
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushShort);
				mCodeBuffer->Add(static_cast<int16_t>(value));
			}
			break;

		case TypeDescriptor::Id::Bool:
			if (value == 0)
			{
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushZeroInteger);
			}
			else {
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushChar);
				mCodeBuffer->Add(static_cast<int8_t>(value));
			}
			break;

		case TypeDescriptor::Id::Int:
			if (value == 0)
			{
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushZeroInteger);
			}
			else {
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushInteger);
				mCodeBuffer->Add(value);
			}
			break;

		default:
			//CompileError("illegal type of expression in statement");
			MANA_BUG("illegal type of expression");
		}
	}

	void CodeGenerator::GenerateConstantFloat(const TypeDescriptor::Id typeId, const float value) const
	{
		switch (typeId)
		{
		case TypeDescriptor::Id::Float:
			if (value == 0.0f)
			{
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushZeroFloat);
			}
			else
			{
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushFloat);
				mCodeBuffer->Add(value);
			}
			break;

		default:
			//CompileError("illegal type of expression in statement");
			MANA_BUG("illegal type of expression");
		}
	}

	/**
	 * Append one code of DataLayout for every element of a type, including padding.
	 * 型の要素ごとに DataLayout の記号を1つずつ追加します。詰め物も含みます。
	 */
	void CodeGenerator::AppendDataLayout(std::string& codes, const std::shared_ptr<TypeDescriptor>& type)
	{
		switch (type->GetId())
		{
		case TypeDescriptor::Id::Char:
		case TypeDescriptor::Id::Bool:
			codes += DataLayout::Int8;
			break;

		case TypeDescriptor::Id::Short:
			codes += DataLayout::Int16;
			break;

		case TypeDescriptor::Id::Int:
			codes += DataLayout::Int;
			break;

		case TypeDescriptor::Id::Float:
			codes += DataLayout::Float;
			break;

		case TypeDescriptor::Id::Actor:
			codes += DataLayout::Pointer;
			break;

		case TypeDescriptor::Id::Reference:
			codes += DataLayout::String;
			break;

		case TypeDescriptor::Id::Array:
			for (address_t i = 0; i < type->GetArraySize(); ++i)
				AppendDataLayout(codes, type->GetComponent());
			break;

		case TypeDescriptor::Id::Struct:
			{
				// シンボルは宣言と逆順に連なっているので、アドレス順に並べます
				std::vector<std::shared_ptr<Symbol>> members;
				for (std::shared_ptr<Symbol> symbol = type->GetSymbolEntry(); symbol; symbol = symbol->GetNext())
				{
					if (symbol->GetClassTypeId() == Symbol::ClassTypeId::ActorVariable)
						members.push_back(symbol);
				}
				std::sort(members.begin(), members.end(), [](const std::shared_ptr<Symbol>& left, const std::shared_ptr<Symbol>& right)
					{
						return left->GetAddress() < right->GetAddress();
					}
				);

				address_t offset = 0;
				for (const auto& member : members)
				{
					const address_t address = static_cast<address_t>(member->GetAddress());
					codes.append(address - offset, DataLayout::Padding);
					AppendDataLayout(codes, member->GetTypeDescriptor());
					offset = address + member->GetTypeDescriptor()->GetMemorySize();
				}
				codes.append(type->GetMemorySize() - offset, DataLayout::Padding);
			}
			break;

		default:
			CompileError("illegal type of member in struct comparison");
			break;
		}
	}

	void CodeGenerator::AddCompareData(const IntermediateLanguage code, const std::shared_ptr<TypeDescriptor>& type) const
	{
		MANA_ASSERT(code == IntermediateLanguage::CompareEqualData || code == IntermediateLanguage::CompareNotEqualData);
		MANA_ASSERT(type && (type->Is(TypeDescriptor::Id::Struct) || type->Is(TypeDescriptor::Id::Reference)));

		std::string codes;
		AppendDataLayout(codes, type);

		// 同じ記号の連続を、繰り返し回数にまとめます
		std::string layout;
		for (size_t begin = 0; begin < codes.size(); )
		{
			const size_t end = std::min(codes.find_first_not_of(codes[begin], begin), codes.size());
			if (end - begin > 1)
				layout += std::to_string(end - begin);
			layout += codes[begin];
			begin = end;
		}
		MANA_ASSERT(DataLayout::GetSize(layout.c_str()) == type->GetMemorySize());

		mCodeBuffer->AddOpecodeAndOperand(code, mDataBuffer->Set(layout));
	}

	/**
	 * Emit an instruction that removes an unused value of the given type from the stack.
	 * A value left behind would be read as an operand of the caller's expression.
	 * 使われない値をスタックから取り除く命令を出力します。
	 * 残した値は、呼び出し元の式のオペランドとして読まれてしまいます。
	 */
	void CodeGenerator::DiscardValue(const std::shared_ptr<TypeDescriptor>& type) const
	{
		// 型が決まらない式は、意味解析の時点でエラーを報告しています
		if (type == nullptr)
			return;

		switch (type->GetId())
		{
		case TypeDescriptor::Id::Void:
			break;

		case TypeDescriptor::Id::Char:
		case TypeDescriptor::Id::Short:
		case TypeDescriptor::Id::Bool:
		case TypeDescriptor::Id::Int:
		case TypeDescriptor::Id::Float:
		case TypeDescriptor::Id::Actor:
		case TypeDescriptor::Id::Reference:
			mCodeBuffer->AddOpecode(IntermediateLanguage::Remove);
			break;

		case TypeDescriptor::Id::Array:
		case TypeDescriptor::Id::Struct:
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::RemoveData, type->GetMemorySize());
			break;

		default:
			CompileError("illegal type of expression in statement");
			break;
		}
	}

	void CodeGenerator::DuplicateValue(const std::shared_ptr<TypeDescriptor>& type) const
	{
		if (type->Is(TypeDescriptor::Id::Array) || type->Is(TypeDescriptor::Id::Struct))
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::DuplicateData, type->GetMemorySize());
		else
			mCodeBuffer->AddOpecode(IntermediateLanguage::Duplicate);
	}

	bool CodeGenerator::IsCompoundAssign(const std::shared_ptr<SyntaxNode>& assign)
	{
		// 代入先は演算の左オペランドです。演算の結果は、型変換のノードに包まれていることがあります
		std::shared_ptr<SyntaxNode> node = assign->GetRightNode();
		while (node && node->IsNot(SyntaxNode::Id::CompoundTarget))
			node = node->GetLeftNode();
		return node != nullptr;
	}

	bool CodeGenerator::HasVariableSubscript(const std::shared_ptr<SyntaxNode>& target)
	{
		for (std::shared_ptr<SyntaxNode> node = target; node; node = node->GetLeftNode())
		{
			if (node->Is(SyntaxNode::Id::Array) && node->GetRightNode()->IsNot(SyntaxNode::Id::Const))
				return true;
		}
		return false;
	}

	void CodeGenerator::Assign(const std::shared_ptr<SyntaxNode>& node, const SyntaxNode::Id valueId)
	{
		const std::shared_ptr<SyntaxNode> target = node->GetLeftNode();
		const std::shared_ptr<SyntaxNode> source = node->GetRightNode();
		const std::shared_ptr<TypeDescriptor> type = target->GetTypeDescriptor();
		const bool needsValue = valueId != SyntaxNode::Id::Assign;
		MANA_ASSERT(node->Is(SyntaxNode::Id::Assign));
		MANA_ASSERT(node->GetBodyNode() == nullptr);

		// エラーを報告した式には、型が無いことがあります
		if (type == nullptr || source->GetTypeDescriptor() == nullptr)
			return;

		if (HasVariableSubscript(target) && IsCompoundAssign(node))
		{
			// 添字を2回評価しないように、代入先のアドレスを1回だけ求めて使い回します
			GenerateCode(target, false);
			mCodeBuffer->AddOpecode(IntermediateLanguage::Duplicate);
			if (valueId == SyntaxNode::Id::PostfixValue)
			{
				// 代入前の値を、アドレスの下に残します
				ResolveLoad(target);
				mCodeBuffer->AddOpecode(IntermediateLanguage::Swap);
				mCodeBuffer->AddOpecode(IntermediateLanguage::Duplicate);
			}
			else if (needsValue)
			{
				mCodeBuffer->AddOpecode(IntermediateLanguage::Duplicate);
			}
			mCompoundTargetAddressIsReady = true;
			GenerateCode(source, true);
			mCodeBuffer->AddOpecode(IntermediateLanguage::Swap);
			ResolveStore(target);
			if (needsValue && valueId != SyntaxNode::Id::PostfixValue)
				ResolveLoad(target);
			return;
		}

		if (valueId == SyntaxNode::Id::PostfixValue)
			GenerateCode(target, true);

		GenerateCode(source, true);
		if (!needsValue || valueId == SyntaxNode::Id::PostfixValue)
		{
			GenerateCode(target, false);
			ResolveStore(target);
			return;
		}

		switch (type->GetId())
		{
		case TypeDescriptor::Id::Char:
		case TypeDescriptor::Id::Short:
		case TypeDescriptor::Id::Bool:
			// 格納すると値が変わることがあるので、代入先から読み直します。
			// [値, アドレス] を [アドレス, 値, アドレス] に並べ替えてから格納します
			GenerateCode(target, false);
			mCodeBuffer->AddOpecode(IntermediateLanguage::Swap);
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::DuplicateData, static_cast<address_t>(sizeof(void*) * 2));
			mCodeBuffer->AddOpecode(IntermediateLanguage::Remove);
			ResolveStore(target);
			ResolveLoad(target);
			break;

		default:
			DuplicateValue(type);
			GenerateCode(target, false);
			ResolveStore(target);
			break;
		}
	}

	////////////////////////////////////////////////////////////////////////////////
	/*!
	 * 式の評価
	 * @param	tree			式のSyntaxNode
	 * @param	enableAssign	trueならば代入式、falseならばそれ以外
	 */
	void CodeGenerator::Expression(const std::shared_ptr<SyntaxNode>& tree, const int32_t enableAssign)
	{
		if (tree == nullptr)
			return;

		//generator_resolve_symbol(tree);

		const int32_t inDepth = mSymbolFactory->OpenBlock(false);

		if (enableAssign)
		{
			if (tree->IsNot(SyntaxNode::Id::Assign) && tree->IsNot(SyntaxNode::Id::Call) &&
				tree->IsNot(SyntaxNode::Id::MemberFunction) && tree->IsNot(SyntaxNode::Id::FloatToInteger))
				CompileError("illegal expression in write-statement");
		}

		GenerateCode(tree, true);

		if (enableAssign && tree->IsNot(SyntaxNode::Id::Assign))
			DiscardValue(tree->GetTypeDescriptor());

		const int32_t out_depth = mSymbolFactory->CloseBlock();
		MANA_VERIFY_MESSAGE(
			inDepth == out_depth,
			Concat({ "ブロックの深さが一致しません in:", std::to_string(inDepth), " out:", std::to_string(out_depth) })
		);
	}


	////////////////////////////////////////////////////////////////////////////////
	void CodeGenerator::GenerateCode(std::shared_ptr<SyntaxNode> node, const int32_t enableLoad)
	{
		if (node == nullptr)
			return;

DO_RECURSIVE:
		mGlobalSemanticAnalyzer->SetCurrentFileInformation(node);

		switch (node->GetId())
		{
		///////////////////////////////////////////////////////////////////////
		// 定数定義に関するノード									
	case SyntaxNode::Id::DefineConstant:
		MANA_ASSERT(node->GetLeftNode() == nullptr);
		MANA_ASSERT(node->GetRightNode() == nullptr);
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

	case SyntaxNode::Id::ConstDeclaration:
		MANA_ASSERT(node->GetLeftNode());
		MANA_ASSERT(node->GetRightNode());
		MANA_ASSERT(node->GetBodyNode());
		break;

	case SyntaxNode::Id::UndefineConstant:
		MANA_ASSERT(node->GetLeftNode() == nullptr);
		MANA_ASSERT(node->GetRightNode() == nullptr);
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

			///////////////////////////////////////////////////////////////////////
			// メモリレイアウトに関するノード
		case SyntaxNode::Id::Allocate:
			// node->GetLeftNode()
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Static:
			// node->GetLeftNode()
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Namespace:
			mGlobalSemanticAnalyzer->BeginNamespaceScope(node->GetString());
			mLocalSemanticAnalyzer->BeginNamespaceScope(node->GetString());
			GenerateCode(node->GetLeftNode(), enableLoad);
			mLocalSemanticAnalyzer->EndNamespaceScope();
			mGlobalSemanticAnalyzer->EndNamespaceScope();
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Using:
			mLocalSemanticAnalyzer->PostResolverResolve(node);
			mGlobalSemanticAnalyzer->AddUsingToNamespaceScope(node);
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

			///////////////////////////////////////////////////////////////////////
			// 構造に関するノード									
		case SyntaxNode::Id::Actor:
		{
			mActorSymbolEntryPointer = mSymbolFactory->Lookup(node->GetString());
			mSymbolFactory->OpenActor(node->GetString());
			GenerateCode(node->GetLeftNode(), enableLoad);
			mSymbolFactory->CloseActor();
			mActorSymbolEntryPointer = nullptr;
		}
		MANA_ASSERT(node->GetRightNode() == nullptr);
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

		case SyntaxNode::Id::Extend:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Module:
		{
			mActorSymbolEntryPointer = mSymbolFactory->Lookup(node->GetString());
			mSymbolFactory->OpenModule(mActorSymbolEntryPointer);
			GenerateCode(node->GetLeftNode(), enableLoad);
			mSymbolFactory->CloseModule(node->GetString());
			mActorSymbolEntryPointer = nullptr;
		}
		MANA_ASSERT(node->GetRightNode() == nullptr);
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

		case SyntaxNode::Id::Phantom:
		{
			mActorSymbolEntryPointer = mSymbolFactory->Lookup(node->GetString());
			mSymbolFactory->OpenActor(node->GetString());
			GenerateCode(node->GetLeftNode(), enableLoad);
			mSymbolFactory->CloseActor();
			mActorSymbolEntryPointer = nullptr;
		}
		MANA_ASSERT(node->GetRightNode() == nullptr);
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

		case SyntaxNode::Id::Struct:
			mSymbolFactory->OpenStructure(node->GetString());
			mLocalSemanticAnalyzer->PostResolverResolve(node->GetLeftNode());
			GenerateCode(node->GetLeftNode(), enableLoad);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mSymbolFactory->CloseStructure();
			break;

			///////////////////////////////////////////////////////////////////////
			// 関数宣言に関するノード									
		case SyntaxNode::Id::Action:
			{
				node->Set(mTypeDescriptorFactory->Get(TypeDescriptor::Id::Void));
				mFunctionSymbolEntryPointer = mSymbolFactory->Lookup(node->GetString());
				{
					mSymbolFactory->OpenFunction(node, true);
					GenerateCode(node->GetLeftNode(), enableLoad);
					mSymbolFactory->CloseFunction(node, true);
					mLocalAddressResolver->ResolveLabels();
				}
				mFunctionSymbolEntryPointer = nullptr;
			}
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::DeclareArgument:
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			MANA_BUG("illegal type of expression");

		case SyntaxNode::Id::DeclareFunction:
		{
			MANA_ASSERT(node->GetSymbol());
			// 関数の戻り値を評価
			GenerateCode(node->GetLeftNode(), enableLoad);
			// シンボルの検索と型の定義
			mFunctionSymbolEntryPointer = node->GetSymbol();
			if (!mFunctionSymbolEntryPointer)
				mFunctionSymbolEntryPointer = mSymbolFactory->Lookup(node->GetString());
			const bool isMemberFunction = mFunctionSymbolEntryPointer &&
				mFunctionSymbolEntryPointer->GetClassTypeId() == Symbol::ClassTypeId::MemberFunction;
			if (mFunctionSymbolEntryPointer)
				node->Set(mFunctionSymbolEntryPointer);

			// 引数の為にスコープを分ける
			mSymbolFactory->OpenBlock(false);
			{
				if (!node->GetSymbol())
				{
					CompileError("function symbol is missing");
					mSymbolFactory->CloseBlock();
					mFunctionSymbolEntryPointer = nullptr;
					break;
				}
				// 引数を登録
				if (isMemberFunction)
				{
					const std::shared_ptr<TypeDescriptor>& receiverType = mSymbolFactory->GetCurrentBlockTypeDescriptor();
					if (receiverType)
					{
						// Since it's a member function, add `this` as the first argument.
						const std::shared_ptr<TypeDescriptor> thisType = mTypeDescriptorFactory->CreateReference(receiverType);
						auto thisTypeNode = std::make_shared<SyntaxNode>(SyntaxNode::Id::TypeDescription);
						thisTypeNode->Set(thisType);

						auto thisDeclaratorNode = std::make_shared<SyntaxNode>(SyntaxNode::Id::Declarator);
						thisDeclaratorNode->Set(std::string_view("this"));

						auto thisDeclareVariableNode = std::make_shared<SyntaxNode>(SyntaxNode::Id::DeclareVariable);
						thisDeclareVariableNode->SetLeftNode(thisTypeNode);
						thisDeclareVariableNode->SetRightNode(thisDeclaratorNode);

						auto thisDeclareArgumentNode = std::make_shared<SyntaxNode>(SyntaxNode::Id::DeclareArgument);
						thisDeclareArgumentNode->SetLeftNode(thisDeclareVariableNode);

						// Add the first argument `this` to Leaf
						if (node->GetRightNode())
						{
							auto leaf = node->GetRightNode();
							while (leaf->GetRightNode())
							{
								leaf = leaf->GetRightNode();
							}
							leaf->SetRightNode(thisDeclareArgumentNode);
						}
						else
						{
							node->SetRightNode(thisDeclareArgumentNode);
						}

						// For each occurrence of this, increase the number of arguments by one.
						node->GetSymbol()->SetNumberOfParameters(
							node->GetSymbol()->GetNumberOfParameters() + 1
						);
					}
				}

				// メンバー関数も呼び出し元へ戻る必要があるので、アクションとしては扱いません
				mSymbolFactory->OpenFunction(node, false);

				mGlobalSemanticAnalyzer->Resolve(node->GetRightNode());
				node->GetSymbol()->SetParameterList(mSymbolFactory->GetLastSymbolEntryInBlock());

				mSymbolFactory->OpenFunction2(node->GetSymbol());

				GenerateCode(node->GetBodyNode(), enableLoad);
				mSymbolFactory->CloseFunction(node, false);
			}
			mSymbolFactory->CloseBlock();
			mLocalAddressResolver->ResolveLabels();

			mFunctionSymbolEntryPointer = nullptr;
		}
		break;

		case SyntaxNode::Id::NativeFunction:
			// node->GetLeftNode()
			// node->GetRightNode()
			// node->GetBodyNode()
			break;

			///////////////////////////////////////////////////////////////////////
			// 変数宣言に関するノード									
		case SyntaxNode::Id::Declarator:
			// node->GetLeftNode()
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::DeclareVariable:
			//symbol_allocate_memory(node->GetRightNode()->GetSymbol(), node->GetLeftNode()->GetTypeDescriptor(), Normal);
			// node->GetLeftNode()
			// node->GetRightNode()
			if (node->GetBodyNode())
			{
				const std::shared_ptr<Symbol> symbol = node->GetRightNode()->GetSymbol();
				if (symbol && symbol->GetClassTypeId() == Symbol::ClassTypeId::LocalVariable)
				{
					// initializer
					GenerateCode(node->GetBodyNode(), enableLoad);
				}
			}
			//resolver_resolve_variable_description(node, Normal);
			/*
			 * GenerateCode(node->GetLeftNode(), enableLoad); // SyntaxNode::Id::TypeDescription
			 * GenerateCode(node->GetRightNode(), enableLoad);// SyntaxNode::Id::Declarator
			 * if(node->GetRightNode()->GetSymbol()->class_type == LocalVariable)
			 * symbol_allocate_memory(node->GetRightNode()->GetSymbol(), node->GetLeftNode()->GetTypeDescriptor(), Normal);
			 */
			break;

		case SyntaxNode::Id::TypeDescription:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			//resolver_resolve_type_description(node);
			mGlobalSemanticAnalyzer->ResolveTypeDescription(node);
			break;

		case SyntaxNode::Id::VariableSize:
			GenerateCode(node->GetLeftNode(), enableLoad);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

			///////////////////////////////////////////////////////////////////////
			// ブロックを伴う制御に関するノード
		case SyntaxNode::Id::Block:
		{
			const int32_t inDepth = mSymbolFactory->OpenBlock(false);

			mLocalSemanticAnalyzer->PostResolverResolve(node->GetLeftNode());
			GenerateCode(node->GetLeftNode(), enableLoad);

			mLocalSemanticAnalyzer->PostResolverResolve(node->GetRightNode());
			GenerateCode(node->GetRightNode(), enableLoad);

			const int32_t out_depth = mSymbolFactory->CloseBlock();
			MANA_VERIFY_MESSAGE(
				inDepth == out_depth,
				Concat({ "ブロックの深さが一致しません in:", std::to_string(inDepth), " out:", std::to_string(out_depth) })
			);
		}
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

		case SyntaxNode::Id::Break:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			if (mLocalAddressResolver->IsLeavingLock(LocalAddressResolver::JumpKind::Break))
				mCodeBuffer->AddOpecode(IntermediateLanguage::PreEmptive);
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch, mLocalAddressResolver->Break(mCodeBuffer->GetSize()));
			break;

		case SyntaxNode::Id::Case:
			mLocalAddressResolver->RegisterSwitchCase(node->GetLeftNode());
			if (node->GetLeftNode() && node->GetLeftNode()->GetTypeDescriptor())
				node->Set(node->GetLeftNode()->GetTypeDescriptor());
			GenerateCode(node->GetRightNode(), enableLoad);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Continue:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			if (mLocalAddressResolver->IsLeavingLock(LocalAddressResolver::JumpKind::Continue))
				mCodeBuffer->AddOpecode(IntermediateLanguage::PreEmptive);
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch, mLocalAddressResolver->Continue(mCodeBuffer->GetSize()));
			break;

		case SyntaxNode::Id::Default:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			mLocalAddressResolver->RegisterSwitchDefault();
			GenerateCode(node->GetBodyNode(), enableLoad);
			break;

		case SyntaxNode::Id::Do:
		{
			mLocalAddressResolver->OpenChain(LocalAddressResolver::JumpChainStatus::Do);
			const address_t address = mCodeBuffer->GetSize();
			GenerateCode(node->GetLeftNode(), enableLoad);
			mLocalAddressResolver->CloseContinueOnly();

			mCodeBuffer->ReplaceAddressAll(Condition(node->GetRightNode(), false), address);
			mLocalAddressResolver->CloseChain();
		}
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

		case SyntaxNode::Id::For:
			/* 'for(GetTypeDescriptor() variable = expression' の形式 */
		{
			//symbol_allocate_memory($2, $1, Normal);
			//Expression(node_create_node(SyntaxNode::Id::NODE_TYPE_ASSIGN, node_create_leaf($2->name), $4), true);
			mLocalAddressResolver->OpenChain(LocalAddressResolver::JumpChainStatus::For);
			//$$ = GetSize();

			//GenerateCode(node->GetLeftNode(), enableLoad);
			mLocalAddressResolver->Break(Condition(node->GetLeftNode(), true));

			GenerateCode(node->GetBodyNode(), enableLoad);

			mLocalAddressResolver->CloseContinueOnly();
			Expression(node->GetRightNode(), true);
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch, mLocalAddressResolver->Continue(mCodeBuffer->GetSize()));
			mLocalAddressResolver->CloseChain();
		}
		break;

		case SyntaxNode::Id::Goto:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mLocalAddressResolver->RegisterGoto(node);
			break;

		case SyntaxNode::Id::Halt:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mCodeBuffer->AddOpecode(IntermediateLanguage::Halt);
			break;

		case SyntaxNode::Id::If:
		{
			address_t address = Condition(node->GetBodyNode(), true);
			GenerateCode(node->GetLeftNode(), enableLoad);
			if (node->GetRightNode())
			{
				// else block
				const address_t else_begin_address = mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch);
				mCodeBuffer->ReplaceAddressAll(address, mCodeBuffer->GetSize());
				GenerateCode(node->GetRightNode(), enableLoad);
				address = else_begin_address;
			}
			mCodeBuffer->ReplaceAddressAll(address, mCodeBuffer->GetSize());
		}
		break;

		case SyntaxNode::Id::Label:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mLocalAddressResolver->RegisterLabel(node);
			break;

		case SyntaxNode::Id::Lock:
			mLocalAddressResolver->OpenChain(LocalAddressResolver::JumpChainStatus::Lock);
			mCodeBuffer->AddOpecode(IntermediateLanguage::NonPreEmptive);
			GenerateCode(node->GetLeftNode(), enableLoad);
			mLocalAddressResolver->CloseChain();
			mCodeBuffer->AddOpecode(IntermediateLanguage::PreEmptive);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Loop:
		{
			mLocalAddressResolver->OpenChain(LocalAddressResolver::JumpChainStatus::Loop);
			const int32_t address = mCodeBuffer->GetSize();
			GenerateCode(node->GetLeftNode(), enableLoad);
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch, address);
			mLocalAddressResolver->CloseChain();
		}
		MANA_ASSERT(node->GetRightNode() == nullptr);
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

		case SyntaxNode::Id::Return:
			if (node->GetLeftNode())
				node->Set(node->GetLeftNode()->GetTypeDescriptor());
			Return(mFunctionSymbolEntryPointer, node);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Rollback:
			GenerateCode(node->GetLeftNode(), enableLoad);
			mCodeBuffer->AddOpecode(IntermediateLanguage::Rollback);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Switch:
		{
			Expression(node->GetLeftNode(), false);
			const int32_t address = mCodeBuffer->GetSize();
			mLocalAddressResolver->OpenChain(LocalAddressResolver::JumpChainStatus::Switch);
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch);
			mLocalAddressResolver->OpenSwitchBlock(node->GetLeftNode()->GetTypeDescriptor());

			GenerateCode(node->GetRightNode(), enableLoad);

			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch, mLocalAddressResolver->Break(mCodeBuffer->GetSize()));
			mCodeBuffer->ReplaceAddressAll(address, mCodeBuffer->GetSize());
			mLocalAddressResolver->ResolveSwitchBlock(shared_from_this());

			// 条件の値は各ラベルで取り除いているので、break はその後ろへ移動します
			mLocalAddressResolver->CloseSwitchBlock();
			mLocalAddressResolver->CloseChain();
		}
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

		case SyntaxNode::Id::While:
		{
			mLocalAddressResolver->OpenChain(LocalAddressResolver::JumpChainStatus::While);
			mLocalAddressResolver->Break(Condition(node->GetLeftNode(), true));
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch, mLocalAddressResolver->Continue(mCodeBuffer->GetSize()));
			mLocalAddressResolver->CloseChain();
		}
		MANA_ASSERT(node->GetBodyNode() == nullptr);
		break;

		///////////////////////////////////////////////////////////////////////
		// 制御に関するノード
		case SyntaxNode::Id::Accept:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mCodeBuffer->AddOpecode(IntermediateLanguage::Comply);
			break;

		case SyntaxNode::Id::Join:
			//generator_resolve_symbol(node);
			mSymbolFactory->AddJoin(shared_from_this(), node->GetLeftNode(), node->GetRightNode());
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Print:
			CallPrint(node->GetLeftNode());
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Reject:
			mCodeBuffer->AddOpecode(IntermediateLanguage::Refuse);
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Request:
			mSymbolFactory->AddRequest(shared_from_this(), IntermediateLanguage::Request, node->GetLeftNode(), node->GetRightNode(), node->GetString());
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::AwaitStart:
			mSymbolFactory->AddRequest(shared_from_this(), IntermediateLanguage::RequestWaitStarting, node->GetLeftNode(), node->GetRightNode(), node->GetString());
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Await:
			mSymbolFactory->AddRequest(shared_from_this(), IntermediateLanguage::RequestWaitEnded, node->GetLeftNode(), node->GetRightNode(), node->GetString());
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Yield:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mCodeBuffer->AddOpecode(IntermediateLanguage::Yield);
			break;

			///////////////////////////////////////////////////////////////////////
			// 二項演算子に関するノード
		case SyntaxNode::Id::Add:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode((node->GetLeftNode()->GetTypeDescriptor())->Is(TypeDescriptor::Id::Float) ? IntermediateLanguage::AddFloat : IntermediateLanguage::AddInteger);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Sub:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode((node->GetLeftNode()->GetTypeDescriptor())->Is(TypeDescriptor::Id::Float) ? IntermediateLanguage::SubtractFloat : IntermediateLanguage::SubtractInteger);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Mul:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode((node->GetLeftNode()->GetTypeDescriptor())->Is(TypeDescriptor::Id::Float) ? IntermediateLanguage::MultiFloat : IntermediateLanguage::MultiInteger);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Div:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode((node->GetLeftNode()->GetTypeDescriptor())->Is(TypeDescriptor::Id::Float) ? IntermediateLanguage::DivideFloat : IntermediateLanguage::DivideInteger);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Rem:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode((node->GetLeftNode()->GetTypeDescriptor())->Is(TypeDescriptor::Id::Float) ? IntermediateLanguage::ModFloat : IntermediateLanguage::ModInteger);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Pow:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode((node->GetLeftNode()->GetTypeDescriptor())->Is(TypeDescriptor::Id::Float) ? IntermediateLanguage::PowFloat : IntermediateLanguage::PowInteger);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::And:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode(IntermediateLanguage::And);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Or:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode(IntermediateLanguage::Or);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Xor:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode(IntermediateLanguage::ExclusiveOr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::LeftShift:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode(IntermediateLanguage::ShiftLeft);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::RightShift:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->AddOpecode(IntermediateLanguage::ShiftRight);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::LogicalAnd:
		case SyntaxNode::Id::LogicalOr:
		case SyntaxNode::Id::Equal:
		case SyntaxNode::Id::GreaterEqual:
		case SyntaxNode::Id::Greater:
		case SyntaxNode::Id::Less:
		case SyntaxNode::Id::LessEqual:
		case SyntaxNode::Id::NotEqual:
			// 比較、論理演算子
			//generator_automatic_cast(node);
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			if (node->GetOpecode() == IntermediateLanguage::CompareEqualData || node->GetOpecode() == IntermediateLanguage::CompareNotEqualData)
				AddCompareData(node->GetOpecode(), node->GetLeftNode()->GetTypeDescriptor());
			else
				mCodeBuffer->AddOpecode(node->GetOpecode());
			break;

			///////////////////////////////////////////////////////////////////////
			// 単項演算子に関するノード
		case SyntaxNode::Id::LogicalNot:
		case SyntaxNode::Id::Not:
			//generator_automatic_cast(node);
			GenerateCode(node->GetLeftNode(), enableLoad);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mCodeBuffer->AddOpecode(node->GetOpecode());
			break;

		case SyntaxNode::Id::Neg:
			GenerateCode(node->GetLeftNode(), enableLoad);
			mCodeBuffer->AddOpecode(node->GetLeftNode()->GetTypeDescriptor()->GetId() == TypeDescriptor::Id::Float ? IntermediateLanguage::MinusFloat : IntermediateLanguage::MinusInteger);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

			///////////////////////////////////////////////////////////////////////
			// 演算に関するノード
		case SyntaxNode::Id::Array:
			/* variable[index] */
			GenerateCode(node->GetRightNode(), true);
			// 乗算の前に添字を検査します。バイト数へ変換してからでは、
			// 大きな添字が int_t で桁あふれして検査をすり抜けます。
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::CheckArrayIndex,
				(node->GetLeftNode()->GetTypeDescriptor())->GetArraySize());
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::PushSize, (node->GetTypeDescriptor())->GetMemorySize());
			mCodeBuffer->AddOpecode(IntermediateLanguage::MultiInteger);
			GenerateCode(node->GetLeftNode(), false);
			mCodeBuffer->AddOpecode(IntermediateLanguage::AddAddress);
			if (enableLoad)
			{
				ResolveLoad(node);
			}
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Assign:
			Assign(node, SyntaxNode::Id::Assign);
			break;

		case SyntaxNode::Id::AssignValue:
		case SyntaxNode::Id::CompoundAssignValue:
		case SyntaxNode::Id::PostfixValue:
			Assign(node->GetLeftNode(), node->GetId());
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::CompoundTarget:
			if (mCompoundTargetAddressIsReady)
			{
				// アドレスは Assign() が既に積んでいます
				mCompoundTargetAddressIsReady = false;
				ResolveLoad(node->GetLeftNode());
			}
			else
			{
				GenerateCode(node->GetLeftNode(), true);
			}
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Call:
			// 関数、アクションを呼びます
			//generator_resolve_symbol(node);
			// resolver_search_symbol_from_name(node)
			if (node->GetSymbol())
			{
				//GenerateCode(node->GetRightNode(), enableLoad);
				Call(node);
			}
			break;

		case SyntaxNode::Id::CallArgument:
			GenerateCode(node->GetLeftNode(), enableLoad);
			GenerateCode(node->GetRightNode(), enableLoad);
			break;

		case SyntaxNode::Id::Const:
			switch (node->GetTypeDescriptor()->GetId())
			{
			case TypeDescriptor::Id::Char:
			case TypeDescriptor::Id::Short:
			case TypeDescriptor::Id::Bool:
			case TypeDescriptor::Id::Int:
				GenerateConstantInteger(node->GetTypeDescriptor()->GetId(), node->GetInt());
				break;

			case TypeDescriptor::Id::Float:
				GenerateConstantFloat(node->GetTypeDescriptor()->GetId(), node->GetFloat());
				break;

			case TypeDescriptor::Id::Nil:
				mCodeBuffer->AddOpecode(IntermediateLanguage::PushZeroInteger);
				break;

			default:
				CompileError("illegal type of expression in statement");
				break;
			}
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::ExpressionIf:
			// 三項演算子
		{
			ConditionCore(node->GetBodyNode());
			const int32_t pc1 = mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::BranchEqual);
			GenerateCode(node->GetLeftNode(), enableLoad);
			const int32_t pc2 = mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch);
			mCodeBuffer->ReplaceAddressAll(pc1, mCodeBuffer->GetSize());
			GenerateCode(node->GetRightNode(), enableLoad);
			mCodeBuffer->ReplaceAddressAll(pc2, mCodeBuffer->GetSize());
		}
		break;

		case SyntaxNode::Id::ExpressionStatement:
			GenerateCode(node->GetLeftNode(), true);
			DiscardValue(node->GetLeftNode()->GetTypeDescriptor());
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::IntegerToFloat:
			GenerateCode(node->GetLeftNode(), enableLoad);
			mCodeBuffer->AddOpecode(IntermediateLanguage::CastIntegerToFloat);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::FloatToInteger:
			GenerateCode(node->GetLeftNode(), enableLoad);
			mCodeBuffer->AddOpecode(IntermediateLanguage::CastFloatToInteger);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::Identifier:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			if (node->GetSymbol())
			{
				bool loadRequested = true;
				switch (node->GetSymbol()->GetClassTypeId())
				{
				case Symbol::ClassTypeId::ConstantInteger:
					GenerateConstantInteger(node->GetSymbol()->GetTypeDescriptor()->GetId(), node->GetSymbol()->GetEtc());
					loadRequested = false;
					break;

				case Symbol::ClassTypeId::ConstantFloat:
					GenerateConstantFloat(node->GetSymbol()->GetTypeDescriptor()->GetId(), node->GetSymbol()->GetFloat());
					loadRequested = false;
					break;

				case Symbol::ClassTypeId::ConstantString:
					mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::PushString, node->GetSymbol()->GetAddress());
					loadRequested = false;
					break;

				case Symbol::ClassTypeId::StaticVariable:
					mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::LoadStaticAddress, node->GetSymbol()->GetAddress());
					break;

				case Symbol::ClassTypeId::GlobalVariable:
					mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::LoadGlobalAddress, node->GetSymbol()->GetAddress());
					break;

				case Symbol::ClassTypeId::ActorVariable:
					mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::LoadSelfAddress, node->GetSymbol()->GetAddress());
					break;

				case Symbol::ClassTypeId::LocalVariable:
					mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::LoadFrameAddress, node->GetSymbol()->GetAddress());
					break;

				case Symbol::ClassTypeId::Type:
					break;

				case Symbol::ClassTypeId::NewSymbol:

				default:
					CompileError("illegal data GetTypeDescriptor()");
					break;
				}

				if (loadRequested && enableLoad)
					ResolveLoad(node);
			}
			break;

		case SyntaxNode::Id::MemberFunction:
			if (node->GetSymbol())
			{
				if (node->GetSymbol()->GetClassTypeId() == Symbol::ClassTypeId::NativeFunction)
				{
					std::shared_ptr<TypeDescriptor> type = node->GetLeftNode()->GetTypeDescriptor();
					if (type)
					{
						while (type->Is(TypeDescriptor::Id::Array))
						{
							type = type->GetComponent();
						}
						if (type->Is(TypeDescriptor::Id::Reference))
						{
							type = type->GetComponent();
						}
					}

					const auto externalName = Concat({ type ? type->GetName() : std::string_view(), "::", node->GetSymbol()->GetName() });
					CallNativeFunction(node->GetSymbol(), node->GetRightNode(), externalName, node->GetLeftNode());
					break;
				}

				std::vector<std::shared_ptr<SyntaxNode>> arguments;
				if (node->GetRightNode())
				{
					for (auto arg = node->GetRightNode(); arg; arg = arg->GetRightNode())
					{
						arguments.push_back(arg->GetLeftNode());
					}
				}

				std::vector<std::shared_ptr<SyntaxNode>> orderedArguments;
				orderedArguments.reserve(arguments.size() + 1);
				for (auto it = arguments.rbegin(); it != arguments.rend(); ++it)
				{
					orderedArguments.push_back(*it);
				}
				orderedArguments.push_back(node->GetLeftNode());

				std::shared_ptr<SyntaxNode> argumentList;
				for (auto it = orderedArguments.begin(); it != orderedArguments.end(); ++it)
				{
					auto argumentNode = std::make_shared<SyntaxNode>(SyntaxNode::Id::CallArgument);
					argumentNode->SetLeftNode(*it);
					argumentNode->SetRightNode(argumentList);
					argumentList = argumentNode;
				}

				auto callNode = std::make_shared<SyntaxNode>(SyntaxNode::Id::Call);
				callNode->Set(node->GetSymbol());
				callNode->SetRightNode(argumentList);
				Call(callNode);
			}
			break;

		case SyntaxNode::Id::MemberVariable:
			MANA_ASSERT(node->GetLeftNode());
			MANA_ASSERT(node->GetRightNode() == nullptr);
			{
				//generator_resolve_symbol(node->GetLeftNode());
				/////resolver_search_symbol_from_name(node);

				if (const std::shared_ptr<TypeDescriptor> type = node->GetLeftNode()->GetTypeDescriptor())
				{
					std::shared_ptr<TypeDescriptor> baseType = type;
					while (baseType->Is(TypeDescriptor::Id::Array))
					{
						baseType = baseType->GetComponent();
					}
					bool loadReference = false;
					if (baseType->Is(TypeDescriptor::Id::Reference))
					{
						baseType = baseType->GetComponent();
						loadReference = true;
					}
					if (baseType->Is(TypeDescriptor::Id::Struct))
					{
						// TODO
						//while (type)
						{
							for (std::shared_ptr<Symbol> symbol = baseType->GetSymbolEntry(); symbol; symbol = symbol->GetNext())
							{
								if (symbol->GetName() == node->GetString() && symbol->GetClassTypeId() == Symbol::ClassTypeId::ActorVariable)
								{
									// variable.member
									mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::PushSize, symbol->GetAddress());
									GenerateCode(node->GetLeftNode(), loadReference ? true : false);
									mCodeBuffer->AddOpecode(IntermediateLanguage::AddAddress);
									if (enableLoad)
										ResolveLoad(node);
									goto ESCAPE;
								}
							}
							//type = GetTypeDescriptor()->parent;
						}
						CompileError("reference to undefined field");
					}
					else
					{
						CompileError("reference to non-struct type");
					}
				}
			}
		ESCAPE:
			break;
#if 0
		case SyntaxNode::Id::NODE_MEMOP:
			/* variable.member */
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::PushSize, node->etc);
			GenerateCode(node->GetLeftNode(), false);
			mCodeBuffer->AddOpecode(IntermediateLanguage::AddInteger);
			if (enableLoad)
			{
				ResolveLoad(node);
			}
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;
#endif
		case SyntaxNode::Id::Sender:
			// senderをpushします
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mCodeBuffer->AddOpecode(IntermediateLanguage::PushSender);
			break;

		case SyntaxNode::Id::Self:
			// nodeをpushします
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mCodeBuffer->AddOpecode(IntermediateLanguage::PushSelf);
			break;

		case SyntaxNode::Id::Priority:
			// priorityをpushします
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mCodeBuffer->AddOpecode(IntermediateLanguage::PushPriority);
			break;

		case SyntaxNode::Id::Sizeof:
			GenerateConstantInteger(TypeDescriptor::Id::Int, node->GetInt());
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			break;

		case SyntaxNode::Id::String:
			MANA_ASSERT(node->GetLeftNode() == nullptr);
			MANA_ASSERT(node->GetRightNode() == nullptr);
			MANA_ASSERT(node->GetBodyNode() == nullptr);
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::PushString, node->GetInt());
			break;
#if 0
		case SyntaxNode::Id::NODE_VARIABLE:
			/* variable */
			GenerateCode(node->GetRightNode(), enableLoad);
			GenerateCode(node->GetLeftNode(), enableLoad);

			//generator_generate_variable_value(node);
			switch ((node->GetSymbol())->class_type)
			{
			case StaticVariable:
				AddOpecodeAndOperand(IntermediateLanguage::LoadStaticAddress, (node->GetSymbol())->address);
				break;

			case GlobalVariable:
				AddOpecodeAndOperand(IntermediateLanguage::LoadGlobalAddress, (node->GetSymbol())->address);
				break;

			case ActorVariable:
				AddOpecodeAndOperand(IntermediateLanguage::LoadSelfAddress, (node->GetSymbol())->address);
				break;

			case LocalVariable:
				AddOpecodeAndOperand(IntermediateLanguage::LoadFrameAddress, (node->GetSymbol())->address);
				break;

			case Type:
				break;

			default:
				CompileError(node, "illegal type of expression in statement");
				break;
			}

			if (enableLoad)
			{
				ResolveLoad(node);
			}

			break;
#endif
		default:
			MANA_BUG("illegal right-hand side value");
		}

		// 子ノードから型を継承する
		//resolver_resolve_type_from_child_node(node);

		if (node->GetNextNode())
		{
			// 末尾再帰なのでgotoにて処理する GenerateCode(node->GetNextNode());
			node = node->GetNextNode();
			goto DO_RECURSIVE;
		}
	}

	const std::shared_ptr<GlobalAddressResolver>& CodeGenerator::GetGlobalAddressResolver()
	{
		return mGlobalAddressResolver;
	}

	const std::shared_ptr<LocalAddressResolver>& CodeGenerator::GetLocalAddressResolver()
	{
		return mLocalAddressResolver;
	}

	void CodeGenerator::Dump(std::ostream& output) const
	{
		const auto codeBuffer = mCodeBuffer->Copy();
		if (codeBuffer)
		{
			address_t pc = 0;
			while (pc < mCodeBuffer->GetSize())
			{
				mSymbolFactory->DumpFunctionNameFromAddress(output, pc);
				output << GetInstructionText(mDataBuffer->GetBuffer(), codeBuffer.get(), pc);
				output << "\n";
				
				output.flush();

				pc += GetInstructionSize(codeBuffer.get(), pc);
			}
		}
	}
}
