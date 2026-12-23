/*!
 * mana (compiler)
 *
 * @author	Shun Moriya
 * @date	2016-
 */

#include "LocalAddressResolver.h"
#include "CodeGenerator.h"
#include "ErrorHandler.h"
#include "SemanticAnalyzer.h"

namespace mana
{
	LocalAddressResolver::LocalAddressResolver(const std::shared_ptr<CodeBuffer>& codeBuffer)
		: mCodeBuffer(codeBuffer)
		, mJumpChainTable()
		, mJumpSwitchStack()
	{
		mJumpChainTablePointer = 0;

		mJumpSwitchStackPointer = 0;
	}

	void LocalAddressResolver::OpenChain(JumpChainStatus status)
	{
		++mJumpChainTablePointer;
		mJumpChainTable.resize(static_cast<size_t>(mJumpChainTablePointer) + 1);
		mJumpChainTable[mJumpChainTablePointer].mStatus = status;
		mJumpChainTable[mJumpChainTablePointer].mBreakChain = -1;
		mJumpChainTable[mJumpChainTablePointer].mContinueChain = -1;
		mJumpChainTable[mJumpChainTablePointer].mStartAddress = mCodeBuffer->GetSize();
	}

	int32_t LocalAddressResolver::FindJumpTarget(const JumpKind kind) const
	{
		int32_t i = mJumpChainTablePointer;
		while (i > 0 && (
			mJumpChainTable[i].mStatus == JumpChainStatus::Lock ||
			(kind == JumpKind::Continue && mJumpChainTable[i].mStatus == JumpChainStatus::Switch)))
		{
			--i;
		}
		return i;
	}

	bool LocalAddressResolver::IsLeavingLock(const JumpKind kind) const
	{
		const int32_t target = FindJumpTarget(kind);
		if (target <= 0)
			return false;

		for (int32_t i = mJumpChainTablePointer; i > target; --i)
		{
			if (mJumpChainTable[i].mStatus == JumpChainStatus::Lock)
				return true;
		}
		return false;
	}

	int32_t LocalAddressResolver::Break(const int32_t newPc)
	{
		int32_t oldPc = -1;

		const int32_t target = FindJumpTarget(JumpKind::Break);
		if (target > 0)
		{
			oldPc = mJumpChainTable[target].mBreakChain;
			mJumpChainTable[target].mBreakChain = newPc;
		}
		else
		{
			CompileError("illegal use of break statement");
		}

		return oldPc;
	}

	int32_t LocalAddressResolver::Continue(const int32_t newPc)
	{
		int32_t oldPc = -1;

		const int32_t target = FindJumpTarget(JumpKind::Continue);
		if (target > 0)
		{
			oldPc = mJumpChainTable[target].mContinueChain;
			mJumpChainTable[target].mContinueChain = newPc;
		}
		else
		{
			CompileError("illegal use of the continue");
		}

		return oldPc;
	}

	void LocalAddressResolver::CloseContinueOnly(void)
	{
		mCodeBuffer->ReplaceAddressAll(
			mJumpChainTable[mJumpChainTablePointer].mContinueChain,
			mCodeBuffer->GetSize()
		);
		mJumpChainTable[mJumpChainTablePointer].mContinueChain = -1;
	}

	void LocalAddressResolver::CloseChain(void)
	{
		mCodeBuffer->ReplaceAddressAll(
			mJumpChainTable[mJumpChainTablePointer].mContinueChain,
			mJumpChainTable[mJumpChainTablePointer].mStartAddress
		);
		mCodeBuffer->ReplaceAddressAll(
			mJumpChainTable[mJumpChainTablePointer].mBreakChain,
			mCodeBuffer->GetSize()
		);
		--mJumpChainTablePointer;
	}

	void LocalAddressResolver::OpenSwitchBlock(const std::shared_ptr<TypeDescriptor>& type)
	{
		++mJumpSwitchStackPointer;
		mJumpSwitchStack.resize(static_cast<size_t>(mJumpSwitchStackPointer) + 1);
		mJumpSwitchStack[mJumpSwitchStackPointer].mFirstEntry = mJumpSwitchEntryStack.size();
		mJumpSwitchStack[mJumpSwitchStackPointer].mDefaultAddress = -1;
		mJumpSwitchStack[mJumpSwitchStackPointer].mType = type;
	}

	int32_t LocalAddressResolver::OpenSwitchLabel()
	{
		// 前の文から続けて実行する場合は、既に値を取り除いているので読み飛ばします
		const auto fallThrough = mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch);

		const int32_t address = mCodeBuffer->GetSize();
		RemoveSwitchValue();

		mCodeBuffer->ReplaceAddressAll(fallThrough, mCodeBuffer->GetSize());
		return address;
	}

	void LocalAddressResolver::RegisterSwitchCase(const std::shared_ptr<SyntaxNode>& node)
	{
		if (mJumpSwitchStackPointer > 0)
			mJumpSwitchEntryStack.push_back({ node, OpenSwitchLabel() });
	}

	void LocalAddressResolver::RegisterSwitchDefault(void)
	{
		if (mJumpSwitchStackPointer > 0 && mJumpSwitchStack[mJumpSwitchStackPointer].mDefaultAddress < 0)
		{
			mJumpSwitchStack[mJumpSwitchStackPointer].mDefaultAddress = OpenSwitchLabel();
		}
		else
		{
			CompileError("illegal default label");
		}
	}

	void LocalAddressResolver::ResolveSwitchBlock(const std::shared_ptr<CodeGenerator>& codeGenerator)
	{
		for (size_t i = mJumpSwitchStack[mJumpSwitchStackPointer].mFirstEntry; i < mJumpSwitchEntryStack.size(); ++i)
		{
			const JumpSwitchEntry* p = &mJumpSwitchEntryStack[i];
			switch (p->mNode->GetTypeDescriptor()->GetId())
			{
			case TypeDescriptor::Id::Char:
			case TypeDescriptor::Id::Short:
			case TypeDescriptor::Id::Bool:
			case TypeDescriptor::Id::Int:
			case TypeDescriptor::Id::Actor:
				mCodeBuffer->AddOpecode(IntermediateLanguage::Duplicate);
				codeGenerator->Expression(p->mNode, false);
				mCodeBuffer->AddOpecode(IntermediateLanguage::CompareEqualInteger);
				mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::BranchNotEqual, p->mAddress);
				break;

			case TypeDescriptor::Id::Float:
				mCodeBuffer->AddOpecode(IntermediateLanguage::Duplicate);
				codeGenerator->Expression(p->mNode, false);
				mCodeBuffer->AddOpecode(IntermediateLanguage::CompareEqualFloat);
				mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::BranchNotEqual, p->mAddress);
				break;

			case TypeDescriptor::Id::Reference:
			case TypeDescriptor::Id::Struct:
			{
				const auto size = p->mNode->GetTypeDescriptor()->GetMemorySize();
				mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::DuplicateData, size);
				codeGenerator->Expression(p->mNode, false);
				codeGenerator->AddCompareData(IntermediateLanguage::CompareEqualData, p->mNode->GetTypeDescriptor());
				mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::BranchNotEqual, p->mAddress);
				break;
			}

			case TypeDescriptor::Id::Void:
			case TypeDescriptor::Id::Array:
			case TypeDescriptor::Id::Module:
			case TypeDescriptor::Id::Nil:
			case TypeDescriptor::Id::Incomplete:
			default:
				MANA_BUG("Illegal type");
			}
		}

		if (mJumpSwitchStack[mJumpSwitchStackPointer].mDefaultAddress > 0)
		{
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch, mJumpSwitchStack[mJumpSwitchStackPointer].mDefaultAddress);
		}

		mJumpSwitchEntryStack.resize(mJumpSwitchStack[mJumpSwitchStackPointer].mFirstEntry);
	}

	void LocalAddressResolver::CloseSwitchBlock(void)
	{
		// どのラベルにも一致しなかった場合だけ、ここを実行します
		RemoveSwitchValue();
		--mJumpSwitchStackPointer;
	}

	void LocalAddressResolver::RemoveSwitchValue()
	{
		switch (mJumpSwitchStack[mJumpSwitchStackPointer].mType->GetId())
		{
		case TypeDescriptor::Id::Char:
		case TypeDescriptor::Id::Short:
		case TypeDescriptor::Id::Bool:
		case TypeDescriptor::Id::Int:
		case TypeDescriptor::Id::Float:
		case TypeDescriptor::Id::Actor:
		case TypeDescriptor::Id::Reference:
			mCodeBuffer->AddOpecode(IntermediateLanguage::Remove);
			break;

		case TypeDescriptor::Id::Struct:
			mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::RemoveData, mJumpSwitchStack[mJumpSwitchStackPointer].mType->GetMemorySize());
			break;

		case TypeDescriptor::Id::Void:
		case TypeDescriptor::Id::Array:
		case TypeDescriptor::Id::Module:
		case TypeDescriptor::Id::Nil:
		case TypeDescriptor::Id::Incomplete:
		default:
			MANA_BUG("Illegal type");
		}
	}

	int32_t LocalAddressResolver::GetCurrentLock() const
	{
		for (int32_t i = mJumpChainTablePointer; i > 0; --i)
		{
			if (mJumpChainTable[i].mStatus == JumpChainStatus::Lock)
				return mJumpChainTable[i].mStartAddress;
		}
		return -1;
	}

	void LocalAddressResolver::RegisterGoto(const std::shared_ptr<SyntaxNode>& node)
	{
		mGotos.push_back({ node, static_cast<int32_t>(mCodeBuffer->AddOpecodeAndOperand(IntermediateLanguage::Branch)), GetCurrentLock() });
	}

	void LocalAddressResolver::RegisterLabel(const std::shared_ptr<SyntaxNode>& node)
	{
		if (!mLabels.insert({ node->GetString(), { node, static_cast<int32_t>(mCodeBuffer->GetSize()), GetCurrentLock() } }).second)
			CompileError({ "label '", node->GetString(), "' already defined" });
	}

	void LocalAddressResolver::ResolveLabels()
	{
		for (const LabelPosition& position : mGotos)
		{
			SemanticAnalyzer::SetCurrentFileInformation(position.mNode);

			const auto label = mLabels.find(position.mNode->GetString());
			if (label == mLabels.end())
				CompileError({ "label '", position.mNode->GetString(), "' used but not defined" });
			else if (label->second.mLock != position.mLock)
				CompileError({ "goto '", position.mNode->GetString(), "' cannot enter or leave a lock block" });
			else
				mCodeBuffer->ReplaceAddressAll(position.mAddress, label->second.mAddress);
		}

		mGotos.clear();
		mLabels.clear();
	}
}
