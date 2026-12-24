/*!
 * mana (library)
 *
 * @author	Shun Moriya
 * @date	2016-
 */

#pragma once
#include "Buffer.h"
#include "FrameBuffer.h"
#include "Event.h"
#include "Stack.h"
#include "common/DataLayout.h"

#include <bitset>
#include <cstddef>
#include <map>
#include <string>
#include <unordered_map>

namespace mana
{
	class VM;

	/*!
	 * Actor class
	 */
	class Actor : Noncopyable, public std::enable_shared_from_this<Actor>
	{
		friend class VM;
		friend struct ActorTestAccess; // Defined only by the embedding tests.

	public:
		//! Constructor
		explicit Actor(const std::shared_ptr<VM>& vm, const address_t variableSize);

		Actor(const Actor&) = delete;
		Actor(Actor&&) noexcept = delete;
		Actor& operator=(const Actor&) = delete;
		Actor& operator=(Actor&&) noexcept = delete;
		virtual ~Actor() = default;
		
		std::shared_ptr<Actor> Clone() const;
		
		bool Run();
		//! アクションを要求し、完了するまで VM 全体を実行して待ちます（他のアクターも動きます）
		bool SyncCall(const int32_t priority, const char* action, const std::shared_ptr<Actor>& sender);
		//! アクションを要求し、完了するまでこのアクターだけを実行します（他のアクターは止まります）
		bool CallExclusive(const int32_t priority, const char* action, const std::shared_ptr<Actor>& sender);
		
		bool Request(const int32_t priority, const char* action, const std::shared_ptr<Actor>& sender);
		void Rollback(const int32_t priority);
		/**
		 * Discard every Action, and accept requests again. It cancels halt and refuse.
		 * すべての Action を破棄し、再び Request を受け付けます。halt と refuse を解除します。
		 */
		void Restart();

		std::string_view GetName();
		uint32_t GetAction(const std::string_view& actionName) const;

		[[nodiscard]] int32_t GetArgumentCount() const;
		[[nodiscard]] int32_t GetArgumentCountByAddress(const uint32_t address) const;
		[[nodiscard]] int32_t GetArgumentSize(const uint32_t address) const;
		[[nodiscard]] bool HasReturnValue(const uint32_t address) const;
		[[nodiscard]] int32_t GetParameterInteger(const int32_t value) const;
		[[nodiscard]] float GetParameterFloat(const int32_t value) const;
		[[nodiscard]] const char* GetParameterString(const int32_t value) const;
		[[nodiscard]] std::shared_ptr<Actor> GetParameterActor(const int32_t value) const;
		[[nodiscard]] Actor* GetParameterActorPointer(const int32_t value) const;
		[[nodiscard]] void* GetParameterPointer(const int32_t value) const;
		[[nodiscard]] void* GetParameterAddress(const int32_t value) const;
		void SetReturnInteger(const int32_t value);
		void SetReturnFloat(const float value);
		void SetReturnString(const char* string);
		void SetReturnActor(const std::shared_ptr<Actor>& actor);
		void SetReturnPointer(void* pointer);
		void SetReturnData(const void* pointer, const int32_t size);

#if MANA_BUILD_TARGET < MANA_BUILD_RELEASE
		[[nodiscard]] std::string_view GetActorName() const;
		void SetActorName(const std::string_view& name);
		[[nodiscard]] std::string GetActionName() const;
		[[nodiscard]] std::string_view GetFunctionName() const;
#endif

		std::shared_ptr<VM> GetVirtualMachine() const;
		[[nodiscard]] bool IsCommandInitialized() const;
		[[nodiscard]] bool IsCommandRepeat() const;

		/**
		 * Whether a native function that repeats is called for the first time after an interrupt ended.
		 * Use it to issue work again that the interrupting action may have changed, such as a movement.
		 * It is true for one call only. IsCommandInitialized() stays true, so time limits are not reset.
		 * 繰り返し中の外部関数が、割り込みの終了後に初めて呼ばれたかを取得します。
		 * 移動など、割り込んだアクションが変更した可能性のある処理を出し直すために使います。
		 * trueになるのは1回の呼び出しだけです。IsCommandInitialized() は true のままなので、
		 * 制限時間などはリセットされません。
		 * @return	True in the first call after an interrupt / 割り込み後の最初の呼び出しなら true
		 */
		[[nodiscard]] bool IsCommandResumed() const;
		[[nodiscard]] bool IsRunning() const;
		void Repeat(const bool initialComplete);
		void Delay(double seconds);
		void Again();
		void Halt();
		void Stop();
		void yield();
		void Accept();
		void Refuse();
		[[nodiscard]] int32_t GetInterruptPriority() const;
		[[nodiscard]] bool IsSynchronized() const;
		void SetSynchronized(const bool synchronized);
		void SetSynchronizedWithPriority(const int32_t priority, const bool synchronized);
		
		[[nodiscard]] EventNameType AddPriorityChangedEvent(const std::function<void(int32_t, int32_t)>& function);
		void RemovePriorityChangedEvent(const EventNameType eventName);

		[[nodiscard]] Stack& GetStack();
		[[nodiscard]] const Stack& GetStack() const;

	private:
		/**
		 * Discard every Action and wait for the next request. Unlike Restart(), halt and refuse are kept.
		 * すべての Action を破棄し、次の Request を待ちます。Restart() と違い、halt と refuse の状態は変えません。
		 */
		void DiscardActions();

		void SetAction(const std::string_view& actionName, const uint32_t address);
		//void Initialize(const ActionInfoHeader* actionInfo);

	private:
		static constexpr int32_t LowestInterruptPriority = std::numeric_limits<int32_t>::lowest();
		static constexpr uint32_t Nil = static_cast<uint32_t>(~0);

		//! 割り込みテーブル
		struct Interrupt final
		{
			std::shared_ptr<Actor> mSender;			//!< 要求したActorオブジェクト
			uint32_t mAddress = Nil;				//!< 割り込み先アドレス
			uint32_t mReturnAddress = Nil;			//!< リターンアドレス
			address_t mFramePointer = Nil;			//!< フレームポインタ
			address_t mStackPointer = Nil;			//!< スタックポインタ
			double mDelayDeadline = 0;
			std::bitset<8> mFlag = 0;
#if MANA_BUILD_TARGET < MANA_BUILD_RELEASE
			std::string mActionName;				//!< 実行中のアクション名
#endif

			enum class Flag : uint8_t
			{
				Initialized,	//!< 初期化済みフラグ
				IsInSyncCall,	//!< 同期実行フラグ
				Repeat,			//!< リピートフラグ
				Suspend,		//!< サスペンドフラグ
				Synchronized,	//!< 同期フラグ
				Resumed,		//!< 命令の繰り返し中に割り込まれ、再開したフラグ
			};
		};

		//! 戻り値
		struct ReturnValue final
		{
			union
			{
				int_t mIntegerValue;				//!< 整数値
				float_t mFloatValue;				//!< 実数値
				const char* mStringValue;			//!< 文字列
				void* mPointerValue;				//!< 構造体
				// 下の定数 ReturnValue::Actor と同名なので、修飾してクラスを指します
				mana::Actor* mActorValue;			//!< アクター
			} mValues;
			int32_t mSize;							//!< サイズ(mPointerValue)

			static constexpr int32_t Invalid = 0;	//!< 戻り値：無効
			static constexpr int32_t Actor = -1;	//!< 戻り値：アクターへの参照
			static constexpr int32_t Integer = -2;	//!< 戻り値：整数
			static constexpr int32_t Float = -3;	//!< 戻り値：小数
			static constexpr int32_t String = -4;	//!< 戻り値：文字列への参照

			ReturnValue()
				: mSize(0)
			{
				mValues.mPointerValue = nullptr;
			}
		};

		/**
		 * Remembers which instruction is calling a native function, and restores the previous state
		 * when it is destroyed. A native function can raise an interrupt on its own actor, which
		 * changes mPc and mInterruptPriority before the call has been completed.
		 * 外部関数を呼び出している命令を記録し、破棄されるときに以前の状態へ戻します。
		 * 外部関数は自分のアクターに割り込みをかけられるため、呼び出しが完了する前に
		 * mPc と mInterruptPriority が変わることがあります。
		 */
		class NativeCallScope final
		{
		public:
			/**
			 * Record the current instruction as the caller.
			 * 現在の命令を呼び出し元として記録します。
			 */
			explicit NativeCallScope(Actor& actor);

			/**
			 * Hide the caller while the actor runs other instructions, for example in SyncCall().
			 * Those instructions consume Repeat and Suspend of the caller when they return to it,
			 * so both are restored afterwards.
			 * SyncCall() などでアクターが別の命令を実行する間、呼び出し元を隠します。
			 * それらの命令は、呼び出し元へ戻るときに Repeat と Suspend を消費するので、
			 * 終了後に両方を元へ戻します。
			 */
			NativeCallScope(Actor& actor, std::nullptr_t);

			NativeCallScope(const NativeCallScope&) = delete;
			NativeCallScope& operator=(const NativeCallScope&) = delete;
			~NativeCallScope();

			/**
			 * Address of the call instruction.
			 * 呼び出し命令のアドレスです。
			 */
			const address_t mPc;

			/**
			 * Priority of the action that called the native function.
			 * 外部関数を呼び出したアクションの優先度です。
			 */
			const int32_t mPriority;

		private:
			/**
			 * Actor that this scope belongs to.
			 * このスコープが属するアクターです。
			 */
			Actor& mActor;

			/**
			 * Scope to restore.
			 * 元に戻すスコープです。
			 */
			const NativeCallScope* const mPrevious;

			/**
			 * Whether to restore Repeat of the hidden caller.
			 * 隠した呼び出し元の Repeat を元へ戻すかを示します。
			 */
			bool mRestoreRepeat = false;

			/**
			 * Whether to restore Suspend of the hidden caller.
			 * 隠した呼び出し元の Suspend を元へ戻すかを示します。
			 */
			bool mRestoreSuspend = false;
		};

		/**
		 * Get the priority of the action whose command is being executed. In a native function this is
		 * the calling action, even after the function has raised an interrupt.
		 * 命令を実行しているアクションの優先度を取得します。外部関数の中では、割り込みを
		 * かけた後でも、呼び出し元のアクションの優先度です。
		 */
		[[nodiscard]] int32_t GetCommandPriority() const;

		std::weak_ptr<VM> mVM;
		std::unordered_map <std::string_view, uint32_t> mActions;
		/**
		 * Frames of the running functions and actions. Addresses stay valid while a frame is alive.
		 * 実行中の関数とアクションのフレームです。フレームの生存中はアドレスが変わりません。
		 */
		FrameBuffer mFrame;
		Stack mStack;
		std::map<int32_t, Interrupt> mInterrupts;
		ReturnValue mReturnValue;
		Event<int32_t, int32_t> mOnPriorityChanged;
		Buffer mVariable;
		address_t mPc = Nil;									//!< プログラムカウンタ
		int32_t mInterruptPriority = LowestInterruptPriority;	//!< 割り込みレベル
		/**
		 * Native call in progress, or nullptr.
		 * 実行中の外部関数の呼び出しです。無い場合は nullptr です。
		 */
		const NativeCallScope* mNativeCall = nullptr;

		std::bitset<8> mFlag = 0;
		enum class Flag : uint8_t
		{
			Halt,			//!< 停止フラグ
			Running,		//!< 実行フラグ
			Touched,		//!< 接触フラグ
			Hided,			//!< 非表示フラグ
			Requested,		//!< リクエストフラグ
			Refused			//!< リクエスト禁止フラグ
		};

#if MANA_BUILD_TARGET < MANA_BUILD_RELEASE
		std::string_view mName;
#endif

	private:
		static void CommandRestart(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandHalt(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandYield(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandSetNonPreemptive(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandSetPreemptive(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushZeroInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushZeroFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushChar(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushShort(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushSize(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushString(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushPriority(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushSelf(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushSender(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandAllocate(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandRelease(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandDuplicate(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandRemove(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadStaticAddress(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadGlobalAddress(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadFrameAddress(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadSelfAddress(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadInt8(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadInt16(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadInt32(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadReference(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandStoreInt8(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandStoreInt16(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandStoreInt32(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandStoreFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandStoreReference(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandBranchEqual(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandBranchNotEqual(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandBranchAway(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandBranchSubRoutine(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCall(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandRequest(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandRequestWaitStarting(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandRequestWaitEnding(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandDynamicRequest(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandDynamicRequestWaitStarting(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandDynamicRequestWaitEnded(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandJoin(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandComply(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandRefuse(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadReturnAddress(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandStoreReturnAddress(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandReturnFromFunction(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandReturnFromAction(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandRollback(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandAddInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandAddAddress(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCheckArrayIndex(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandAddFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandDivideInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandDivideFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandMinusInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandMinusFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandModInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandModFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandMultiplyInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandMultiplyFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandSubtractInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandSubtractFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandAnd(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandExclusiveOr(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLogicalAnd(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLogicalOr(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandNot(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLogicalNot(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandOr(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandShiftLeft(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandShiftRight(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandSwap(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPowInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPowFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareEqualInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareEqualFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareGreaterEqualInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareGreaterEqualFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareGreaterInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareGreaterFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareNotEqualInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareNotEqualFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareLessEqualInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareLessEqualFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareLessInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareLessFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandIntegerToFloat(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandFloatToInteger(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandPushActor(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandLoadData(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandStoreData(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandDuplicateData(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandRemoveData(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareEqualData(const std::shared_ptr<VM>& vm, Actor& self);
		static void CommandCompareNotEqualData(const std::shared_ptr<VM>& vm, Actor& self);

		/**
		 * Remove two Struct values from the stack and compare them. The operand of the current
		 * instruction is the address of a DataLayout string.
		 * スタックから2つのStructの値を取り除き、比較します。
		 * 現在の命令のオペランドは、DataLayout の文字列のアドレスです。
		 * @return	True if the contents are equal / 内容が等しければ true
		 */
		static bool PopAndCompareData(const std::shared_ptr<VM>& vm, Actor& self);

		/**
		 * Stop at a command that the compiler never generates, such as the order of two Structs.
		 * Structの大小比較など、コンパイラが出力しない命令で停止します。
		 */
		static void CommandUnsupported(const std::shared_ptr<VM>& vm, Actor& self);

		static void CommandPrint(const std::shared_ptr<VM>& vm, Actor& self);
	};
}

#if MANA_BUILD_TARGET > MANA_BUILD_DEBUG
//! 引数の数を調べ、一致しない場合はreturnします
#define MANA_ASSERT_PARAMETER(P, I) {					\
	if(P->GetArgumentCount() != I)						\
		return;											\
}
#else
//! 引数の数を調べ、一致しない場合は警告を表示してreturnします
#define MANA_ASSERT_PARAMETER(P, I)	\
	if((P)->GetArgumentCount() != (I)){	\
		 MANA_PRINT({ "ERROR: ", (P)->GetName(), ": function ", (P)->GetFunctionName(), " number of arguments ", std::to_string((P)->GetArgumentCount()), " correct ", std::to_string(I), "\n" });\
		 return;					\
	}
#endif

#include "Actor.inl"
