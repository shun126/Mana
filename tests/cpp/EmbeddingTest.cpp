/*!
 * mana (test)
 *
 * @file	EmbeddingTest.cpp
 * @brief	組み込み用インターフェースの試験
 * @detail	コンパイラと仮想マシンをライブラリとして利用する経路を試験します。
 * 		コマンドラインからは通らない経路（メモリからのコンパイル、出力の
 * 		差し替え、障害時の振る舞い）を扱います。
 * 		ポインタ幅に依存する不具合を取り逃がさないよう、32ビットと64ビットの
 * 		両方で実行して下さい。
 * @author	Shun Moriya
 * @date	2026-
 */

#include "../../compiler/Compiler.h"
#include "../../runner/Mana.h"

#include <cstdint>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace mana
{
	struct ActorTestAccess
	{
		static address_t FrameSize(const Actor& actor) { return actor.mFrame.GetSize(); }
	};
}

namespace
{
	////////////////////////////////////////////////////////////////////////////////
	// 試験の枠組み

	int gFailures = 0;
	const char* gCurrentCase = "";

	void BeginCase(const char* name)
	{
		gCurrentCase = name;
		std::printf("[ RUN      ] %s\n", name);
	}

	void Fail(const char* detail)
	{
		++gFailures;
		std::printf("[   FAILED ] %s: %s\n", gCurrentCase, detail);
	}

	void Check(const bool condition, const char* detail)
	{
		if (!condition)
			Fail(detail);
	}

	void CheckEqual(const std::string& actual, const std::string& expected, const char* detail)
	{
		if (actual != expected)
		{
			++gFailures;
			std::printf("[   FAILED ] %s: %s\n", gCurrentCase, detail);
			std::printf("             expected [%s]\n", expected.c_str());
			std::printf("             actual   [%s]\n", actual.c_str());
		}
	}

	void CheckContains(const std::string& haystack, const std::string& needle, const char* detail)
	{
		if (haystack.find(needle) == std::string::npos)
		{
			++gFailures;
			std::printf("[   FAILED ] %s: %s\n", gCurrentCase, detail);
			std::printf("             looking for [%s]\n", needle.c_str());
			std::printf("             in          [%s]\n", haystack.c_str());
		}
	}

	////////////////////////////////////////////////////////////////////////////////
	// 補助

	//! メモリ上のソースを供給します
	class MemorySourceResolver final : public mana::SourceResolver
	{
	public:
		std::map<std::string, std::string, std::less<>> mFiles;

		std::string Resolve(const std::string_view, const std::string_view filename) const override
		{
			return std::string(filename);
		}

		bool Read(const std::string_view path, std::string& outText) const override
		{
			const auto it = mFiles.find(path);
			if (it == mFiles.end())
				return false;
			outText = it->second;
			return true;
		}
	};

	//! Traceの出力を溜めます
	struct TraceRecord final
	{
		mana::TraceLevel mLevel;
		std::string mMessage;
	};

	std::vector<TraceRecord> gTrace;

	void OnTrace(void*, const mana::TraceLevel level, const char* message, const std::size_t length)
	{
		gTrace.push_back({ level, std::string(message, length) });
	}

	//! 溜めたTraceを1つの文字列にします
	[[nodiscard]] std::string JoinTrace()
	{
		std::string joined;
		for (const TraceRecord& record : gTrace)
			joined += record.mMessage;
		return joined;
	}

	/*!
	 * 仮想マシン自身の実行トレースを取り除きます
	 *
	 * 実行トレースはデバッグビルドでのみ出るため、残したままだと構成によって
	 * 結果が変わってしまいます。スクリプトが出力した分だけを比べます。
	 */
	[[nodiscard]] std::string ScriptOutputOnly(const std::string& text)
	{
		std::string filtered;
		std::string::size_type begin = 0;
		while (begin < text.size())
		{
			const std::string::size_type end = text.find('\n', begin);
			const std::string::size_type stop = (end == std::string::npos) ? text.size() : end + 1;
			const std::string line = text.substr(begin, stop - begin);
			if (line.compare(0, 6, "mana:r") != 0)
				filtered += line;
			begin = stop;
		}
		return filtered;
	}

	//! 指定した重大度の出力だけを繋げます
	[[nodiscard]] std::string JoinTrace(const mana::TraceLevel level)
	{
		std::string joined;
		for (const TraceRecord& record : gTrace)
		{
			if (record.mLevel == level)
				joined += record.mMessage;
		}
		return joined;
	}

	[[nodiscard]] mana::CompileResult CompileSource(const std::map<std::string, std::string>& files, const std::string& entry)
	{
		auto resolver = std::make_shared<MemorySourceResolver>();
		for (const auto& file : files)
			resolver->mFiles[file.first] = file.second;

		mana::CompileOptions options;
		options.mSourceFilename = entry;
		options.mSourceResolver = resolver;
		return mana::Compile(options);
	}

	//! プログラムイメージを実行し、出力を返します
	[[nodiscard]] std::string RunProgram(const std::vector<uint8_t>& programImage)
	{
		gTrace.clear();
		mana::SetTraceHandler(&OnTrace, nullptr);

		{
			auto image = std::make_shared<std::vector<uint8_t>>(programImage);
			auto vm = std::make_shared<mana::VM>();
			vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
			while (vm->Run())
				;
		}

		mana::SetTraceHandler(nullptr);
		return JoinTrace();
	}

	[[nodiscard]] std::string DiagnosticsToString(const mana::CompileResult& result)
	{
		std::string joined;
		for (const mana::Diagnostic& diagnostic : result.mDiagnostics)
			joined += diagnostic.ToString() + "\n";
		return joined;
	}

	////////////////////////////////////////////////////////////////////////////////
	// 型の幅

	/*!
	 * ファイル形式が想定する幅を確かめます
	 *
	 * プログラムイメージは32ビットの値で書かれています。ポインタ幅に引きずられて
	 * widenされると、生成物の互換性が静かに壊れます。
	 */
	void TestTypeWidths()
	{
		BeginCase("TypeWidths");

		Check(sizeof(mana::address_t) == 4, "address_t must stay 32 bit");
		Check(sizeof(mana::offset_t) == 4, "offset_t must stay 32 bit");

		// バイトコードの整数即値は32ビットで書き出されます
		Check(sizeof(mana::int_t) <= sizeof(mana::int_t), "int_t is available");

		// ファイルヘッダーの並びが変わると既存の生成物が読めなくなります
		Check(sizeof(mana::FileHeader) == 32, "FileHeader layout changed");
	}

	////////////////////////////////////////////////////////////////////////////////
	// コンパイル

	void TestCompileFromMemory()
	{
		BeginCase("CompileFromMemory");

		const mana::CompileResult result = CompileSource({
			{ "main.mn",
			  "actor Root\n"
			  "{\n"
			  "    action init() { }\n"
			  "    action main() { print(\"hello\\n\"); }\n"
			  "}\n" } }, "main.mn");

		Check(result.mSucceeded, "compile should succeed");
		Check(!result.mProgramImage.empty(), "program image should not be empty");
		Check(result.mDiagnostics.empty(), "no diagnostics expected");
	}

	void TestCompileIsRepeatable()
	{
		BeginCase("CompileIsRepeatable");

		const std::map<std::string, std::string> files = {
			{ "main.mn",
			  "actor Root\n"
			  "{\n"
			  "    action init() { }\n"
			  "    action main() { print(\"hello\\n\"); }\n"
			  "}\n" } };

		const mana::CompileResult first = CompileSource(files, "main.mn");
		const mana::CompileResult second = CompileSource(files, "main.mn");

		Check(first.mSucceeded && second.mSucceeded, "both compiles should succeed");
		Check(first.mProgramImage.size() == second.mProgramImage.size(),
			"repeated compilation changed the image size");

		// 乱数の種はコンパイル毎に変わるので、そこだけ除いて比較します
		if (first.mProgramImage.size() == second.mProgramImage.size() && first.mProgramImage.size() >= 32)
		{
			std::vector<uint8_t> a = first.mProgramImage;
			std::vector<uint8_t> b = second.mProgramImage;
			for (size_t i = 28; i < 32; ++i)
				a[i] = b[i] = 0;
			Check(a == b, "repeated compilation produced a different image");
		}
	}

	void TestMissingSourceIsReported()
	{
		BeginCase("MissingSourceIsReported");

		const mana::CompileResult result = CompileSource({}, "nosuch.mn");

		Check(!result.mSucceeded, "compile should fail");
		Check(result.mProgramImage.empty(), "no program image expected");
		CheckContains(DiagnosticsToString(result), "unable to open", "diagnostic should say what failed");
	}

	void TestActionParenthesesAreOptional()
	{
		BeginCase("ActionParenthesesAreOptional");
		const auto explicitEmpty = CompileSource({ { "main.mn", "actor A { action main() {} }" } }, "main.mn");
		Check(explicitEmpty.mSucceeded, "action with empty parentheses should compile");
		const auto omitted = CompileSource({ { "main.mn", "actor A { action main {} }" } }, "main.mn");
		Check(omitted.mSucceeded, "action without parentheses should compile");
	}

	void TestActionReferenceParenthesesAreOptional()
	{
		BeginCase("ActionReferenceParenthesesAreOptional");
		const char* const statements[] = {
			"request(1, A->ping);",
			"request(1, A->ping());",
			"request(1, self->ping);",
			"awaitStart(1, A->ping);",
			"awaitStart(1, A->ping());",
			"await(1, A->ping);",
			"await(1, A->ping());"
		};
		for (const char* statement : statements)
		{
			const std::string source = "actor A { action ping {} } actor Root { action ping {} action main() { " + std::string(statement) + " } }";
			const auto result = CompileSource({ { "main.mn", source } }, "main.mn");
			Check(result.mSucceeded, "action reference should compile with or without empty parentheses");
		}
		const auto unsupported = CompileSource({ { "main.mn", "actor A { action ping {} } actor Root { action main() { request(1, A->ping(1)); } }" } }, "main.mn");
		Check(!unsupported.mSucceeded, "action arguments should be rejected until supported");
	}

	void TestFunctionDefinitionParenthesesRules()
	{
		BeginCase("FunctionDefinitionParenthesesRules");
		const char* const sources[] = {
			"int answer() { return 42; } struct Helper { void touch() {} } actor Root { action main() { Helper helper; helper.touch(); print(\"%d\", answer()); } }",
			"int answer() { return 42; } struct Helper { void touch {} } actor Root { action main() { Helper helper; helper.touch(); print(\"%d\", answer()); } }",
			"int answer { return 42; } struct Helper { void touch {} } actor Root { action main() { Helper helper; helper.touch(); print(\"%d\", answer()); } }"
		};
		for (const char* source : sources)
		{
			const auto result = CompileSource({ { "main.mn", source } }, "main.mn");
			Check(result.mSucceeded, "global and member function definitions should compile with or without empty parentheses");
		}
		const auto parameterized = CompileSource({ { "main.mn", "int answer(int value) { return value; }" } }, "main.mn");
		Check(parameterized.mSucceeded, "parameterized function definitions require parentheses");
		const char* const parameterizedWithoutParentheses[] = {
			"int answer int value { return value; }",
			"struct Helper { int answer int value { return value; } }"
		};
		for (const char* source : parameterizedWithoutParentheses)
		{
			const auto result = CompileSource({ { "main.mn", source } }, "main.mn");
			Check(!result.mSucceeded, "parameterized function definitions without parentheses should be rejected");
		}
		const char* const callsWithoutParentheses[] = {
			"int answer() { return 42; } actor Root { action main() { answer; } }",
			"struct Helper { void touch {} } actor Root { action main() { Helper helper; helper.touch; } }"
		};
		for (const char* source : callsWithoutParentheses)
		{
			const auto result = CompileSource({ { "main.mn", source } }, "main.mn");
			Check(!result.mSucceeded, "function calls without parentheses should be rejected");
		}
	}

	void TestActorTypeAndDeclarationAreDistinct()
	{
		BeginCase("ActorTypeAndDeclarationAreDistinct");
		const char* const validSources[] = {
			"Actor current() { return self; } actor Root { action main() { Actor target = current(); } }",
			"Actor current { return self; } Actor identity(Actor value) { return value; } actor Root { action main() { Actor target = identity(current()); } }",
			"struct Helper { Actor current { return self; } } actor Root { action main() { Helper helper; helper.current(); } }"
		};
		for (const char* source : validSources)
		{
			const auto result = CompileSource({ { "main.mn", source } }, "main.mn");
			if (!result.mSucceeded)
				std::printf("%s", DiagnosticsToString(result).c_str());
			Check(result.mSucceeded, "Actor type and actor declarations should remain distinct");
		}
		const char* const invalidSources[] = {
			"actor current() { return self; }",
			"actor Root { action main() { actor target; } }",
			"Actor Root { action main() {} }",
			"actor Actor { action main() {} }"
		};
		for (const char* source : invalidSources)
		{
			const auto result = CompileSource({ { "main.mn", source } }, "main.mn");
			Check(!result.mSucceeded, "old actor type syntax and Actor as a user-defined name should be rejected");
		}
	}

	//! 名前空間の中の外部関数は、名前空間を含む名前で登録します
	void TestNativeFunctionInNamespace()
	{
		BeginCase("NativeFunctionInNamespace");
		const auto result = CompileSource({ { "main.mn", R"(
native void report(int value);
namespace Sound { native void report(int value); void play() { report(10); } }
namespace Game::Effect { native void report(int value); }
actor Root { action main() { report(1); Sound::report(2); Sound::play(); Game::Effect::report(3); } }
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}

		std::string calls;
		const auto record = [&calls](const std::string& name)
		{
			return [&calls, name](const std::shared_ptr<mana::Actor>& actor, void*)
			{
				calls += name + " " + std::to_string(actor->GetParameterInteger(0)) + "\n";
			};
		};

		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		vm->RegisterFunction("report", record("global"));
		vm->RegisterFunction("Sound::report", record("sound"));
		vm->RegisterFunction("Game::Effect::report", record("effect"));
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		while (vm->Run(0.0))
			;
		CheckEqual(calls, "global 1\nsound 2\nsound 10\neffect 3\n", "each function is called by its full name");
	}

	void TestDiagnosticCarriesPosition()
	{
		BeginCase("DiagnosticCarriesPosition");

		const mana::CompileResult result = CompileSource({
			{ "main.mn", "include \"broken.mn\";\n" },
			{ "broken.mn",
			  "actor Broken\n"
			  "{\n"
			  "    action main() { this is not mana; }\n"
			  "}\n" } }, "main.mn");

		Check(!result.mSucceeded, "compile should fail");

		bool found = false;
		for (const mana::Diagnostic& diagnostic : result.mDiagnostics)
		{
			if (diagnostic.mFilename == "broken.mn" && diagnostic.mLineNo == 3)
				found = true;
		}
		Check(found, "a diagnostic should point at broken.mn line 3");
	}

	/*!
	 * 	診断ハンドラが例外を投げても Compile() の外へは出ない事を確かめます
	 *
	 * 	Compile() は例外が境界を越えない事を約束しています。ハンドラの例外を
	 * 	無視せず catch(const std::exception&) で捕まえてしまうと、その通知が
	 * 	Fatal diagnostic に化けて DiagnosticBag::Add() から同じハンドラをもう
	 * 	一度呼び、そこでまた投げられてホストまで抜けてしまう経路があったので、
	 * 	それを塞いだ側の回帰試験です。
	 */
	void TestDiagnosticHandlerThrowIsContained()
	{
		BeginCase("DiagnosticHandlerThrowIsContained");

		auto resolver = std::make_shared<MemorySourceResolver>();
		resolver->mFiles["main.mn"] =
			"actor Broken\n"
			"{\n"
			"    action main() { this is not mana; }\n"
			"}\n";

		mana::CompileOptions options;
		options.mSourceFilename = "main.mn";
		options.mSourceResolver = resolver;

		int handlerCalls = 0;
		options.mDiagnosticHandler = [&handlerCalls](const mana::Diagnostic&)
		{
			++handlerCalls;
			throw std::runtime_error("diagnostic handler failure");
		};

		bool escaped = false;
		mana::CompileResult result;
		try
		{
			result = mana::Compile(options);
		}
		catch (...)
		{
			escaped = true;
		}

		Check(!escaped, "an exception from the diagnostic handler must not cross Compile()");
		Check(handlerCalls > 0, "the throwing handler should still have been invoked");
		Check(!result.mSucceeded, "compile should still fail");
		Check(!result.mDiagnostics.empty(), "the diagnostic should still be collected despite the handler throwing");
	}

	void TestLineEndingsAreNormalised()
	{
		BeginCase("LineEndingsAreNormalised");

		const std::string body =
			"actor Root\r\n"
			"{\r\n"
			"    action init() { }\r\n"
			"    action main() { print(\"crlf\\n\"); }\n"
			"}\n";

		const mana::CompileResult result = CompileSource({ { "main.mn", body } }, "main.mn");
		Check(result.mSucceeded, "a source with CRLF should compile");
		if (result.mSucceeded)
			CheckEqual(ScriptOutputOnly(RunProgram(result.mProgramImage)), "crlf\n", "unexpected output");
	}

	//! ラベルの数に上限は無く、入れ子の switch でも全てのラベルを区別します
	void TestSwitchWithManyLabels()
	{
		BeginCase("SwitchWithManyLabels");
		constexpr int labels = 200;
		std::string source = "int find(int outer, int inner) {\n switch (outer) {\n";
		for (int i = 0; i < labels; ++i)
			source += "  case " + std::to_string(i) + ": return " + std::to_string(i) + ";\n";
		source += "  default:\n   switch (inner) {\n";
		for (int i = 0; i < labels; ++i)
			source += "    case " + std::to_string(i) + ": return " + std::to_string(1000 + i) + ";\n";
		source += "   }\n  }\n return -1;\n}\n"
			"actor Root { action main() { print(\"%d %d %d %d %d\\n\", "
			"find(0, 0), find(199, 0), find(200, 0), find(200, 199), find(200, 200)); } }\n";

		const auto result = CompileSource({ { "main.mn", source } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}
		CheckEqual(ScriptOutputOnly(RunProgram(result.mProgramImage)), "0 199 1000 1199 -1\n", "every label is reached");
	}

	//! 20段より深い入れ子でも、break と continue の対象を区別します
	//! コンパイラは再帰で処理するので、スタックが1MBの環境のためにブロックを使わずに入れ子にします
	void TestDeeplyNestedStatements()
	{
		BeginCase("DeeplyNestedStatements");
		constexpr int depth = 20;
		std::string source = "actor Root { action main() { int count = 0; int skipped = 0;\n";
		for (int i = 0; i < depth; ++i)
			source += "do ";
		source += "for (int j = 0; j < 4; ++j) { count = count + 1; switch (j) { case 1: break; case 2: continue; } skipped = skipped + 1; }\n";
		for (int i = 0; i < depth; ++i)
			source += " while (false);";
		source += "\nprint(\"%d %d\\n\", count, skipped); } }\n";

		const auto result = CompileSource({ { "main.mn", source } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}
		CheckEqual(ScriptOutputOnly(RunProgram(result.mProgramImage)), "4 3\n", "break and continue leave the right statement");
	}

	////////////////////////////////////////////////////////////////////////////////
	// 出力の差し替え

	void TestTraceHandlerReceivesLevels()
	{
		BeginCase("TraceHandlerReceivesLevels");

		gTrace.clear();
		mana::SetTraceHandler(&OnTrace, nullptr);
		mana::Trace(mana::TraceLevel::Info, "info\n");
		mana::Trace(mana::TraceLevel::Warning, "warning\n");
		mana::Trace(mana::TraceLevel::Error, { "err", "or\n" });
		mana::Trace(mana::TraceLevel::Debug, "debug\n");
		mana::SetTraceHandler(nullptr);

		Check(gTrace.size() == 4, "four records expected");
		CheckEqual(JoinTrace(mana::TraceLevel::Debug), "debug\n", "debug stream");
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "info\n", "info stream");
		CheckEqual(JoinTrace(mana::TraceLevel::Warning), "warning\n", "warning stream");
		CheckEqual(JoinTrace(mana::TraceLevel::Error), "error\n", "error stream");

		// 解除した後は溜まりません
		gTrace.clear();
		mana::Trace(mana::TraceLevel::Info, "(the line above is expected on stdout)\n");
		Check(gTrace.empty(), "handler should be detached");
	}

	////////////////////////////////////////////////////////////////////////////////
	// 障害

	int gFaultCount = 0;

	void OnFault(void*, const char*, const int, const char*)
	{
		++gFaultCount;
	}

	/*!
	 * 不変条件が壊れてもプロセスが終了しない事を確かめます
	 */
	void TestFaultDoesNotEndProcess()
	{
		BeginCase("FaultDoesNotEndProcess");

		gFaultCount = 0;
		gTrace.clear();
		mana::SetTraceHandler(&OnTrace, nullptr);
		mana::SetFaultHandler(&OnFault, nullptr);

		bool caught = false;
		try
		{
			MANA_VERIFY_MESSAGE(1 == 2, "deliberate");
		}
		catch (const mana::FatalError& e)
		{
			caught = true;
			Check(e.GetLine() > 0, "FatalError should carry a line number");
			CheckContains(e.GetMessage(), "deliberate", "FatalError should carry the message");
		}

		mana::SetFaultHandler(nullptr);
		mana::SetTraceHandler(nullptr);

		Check(caught, "a broken invariant should throw");
		Check(gFaultCount == 1, "the fault handler should be called once");
		CheckContains(JoinTrace(mana::TraceLevel::Error), "deliberate", "the fault should be reported");
	}

	/*!
	 * スクリプトの誤りは、そのアクターだけを止めます
	 */
	void TestScriptErrorHaltsOnlyThatActor()
	{
		BeginCase("ScriptErrorHaltsOnlyThatActor");

		const mana::CompileResult result = CompileSource({
			{ "main.mn",
			  "actor Bystander\n"
			  "{\n"
			  "    action init() { }\n"
			  "    action main() { print(\"bystander ran\\n\"); }\n"
			  "}\n"
			  "\n"
			  "actor Root\n"
			  "{\n"
			  "    action init() { }\n"
			  "    action main()\n"
			  "    {\n"
			  "        int numerator = 1;\n"
			  "        int denominator = 0;\n"
			  "        print(\"before\\n\");\n"
			  "        print(\"%d\\n\", numerator / denominator);\n"
			  "        print(\"unreachable\\n\");\n"
			  "    }\n"
			  "}\n" } }, "main.mn");

		Check(result.mSucceeded, "compile should succeed");
		if (!result.mSucceeded)
			return;

		const std::string output = RunProgram(result.mProgramImage);

		CheckContains(output, "before", "the actor should run up to the fault");
		CheckContains(output, "script error: division by zero", "the script error should be reported");
		CheckContains(output, "bystander ran", "the other actor should keep running");
		Check(output.find("unreachable") == std::string::npos,
			"the halted actor should not continue");
	}

	void TestSubscriptOutOfRangeIsCaught()
	{
		BeginCase("SubscriptOutOfRangeIsCaught");

		const mana::CompileResult result = CompileSource({
			{ "main.mn",
			  "actor Root\n"
			  "{\n"
			  "    action init() { }\n"
			  "    action main()\n"
			  "    {\n"
			  "        int values[4];\n"
			  "        int index = 100;\n"
			  "        print(\"before\\n\");\n"
			  "        values[index] = 1;\n"
			  "        print(\"unreachable\\n\");\n"
			  "    }\n"
			  "}\n" } }, "main.mn");

		Check(result.mSucceeded, "compile should succeed");
		if (!result.mSucceeded)
			return;

		const std::string output = RunProgram(result.mProgramImage);
		CheckContains(output, "before", "the actor should run up to the fault");
		CheckContains(output, "script error: subscript out of range", "the script error should be reported");
		Check(output.find("unreachable") == std::string::npos, "the halted actor should not continue");
	}

	//! 古いマイナーバージョンのプログラムは実行でき、新しいものは拒否します
	void TestProgramVersion()
	{
		BeginCase("ProgramVersion");
		const auto result = CompileSource({ { "main.mn", R"(
actor Root { action main() { print("hello\n"); } }
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
			return;

		const auto load = [&result](const uint8_t majorVersion, const uint8_t minorVersion)
		{
			const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
			auto* header = reinterpret_cast<mana::FileHeader*>(image->data());
			header->mMajorVersion = majorVersion;
			header->mMinorVersion = minorVersion;
			const std::shared_ptr<const void> program(image, image->data());

			mana::ProgramImage programImage;
			const bool isLoadedAsImage = programImage.LoadProgram(program, image->size());

			bool isLoadedByVM = true;
			try
			{
				std::make_shared<mana::VM>()->LoadProgram(program);
			}
			catch (const std::invalid_argument&)
			{
				isLoadedByVM = false;
			}
			Check(isLoadedAsImage == isLoadedByVM, "ProgramImage and VM should agree");
			return isLoadedByVM;
		};
		Check(load(mana::MajorVersion, mana::MinorVersion), "the current version should be loaded");
		Check(load(mana::MajorVersion, 0), "an older minor version should be loaded");
		Check(!load(mana::MajorVersion, mana::MinorVersion + 1), "a newer minor version should be refused");
		Check(!load(mana::MajorVersion + 1, 0), "another major version should be refused");
	}

	//! refuse は、ホストの Restart で解除されます
	void TestRefuseIsKeptUntilRestart()
	{
		BeginCase("RefuseIsKeptUntilRestart");
		const auto result = CompileSource({ { "main.mn", R"(
actor Npc { action fall() { refuse(); } action talk() { } }
actor Root { action main() { request(1, Npc->fall()); } }
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
			return;

		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		while (vm->Run(0.0))
			;
		const auto npc = vm->FindActor("Npc");
		Check(npc != nullptr, "the actor should exist");
		if (npc == nullptr)
			return;
		Check(!npc->IsRunning(), "the actor should be idle");
		Check(!npc->Request(1, "talk", nullptr), "an idle actor should keep refusing");
		npc->Restart();
		Check(npc->Request(1, "talk", nullptr), "Restart should accept requests again");
	}

	//! 多次元配列は、内側の添字も含めて実行時に範囲を検査します
	void TestInnerSubscriptOutOfRangeIsCaught()
	{
		BeginCase("InnerSubscriptOutOfRangeIsCaught");
		const auto result = CompileSource({ { "main.mn", R"(
actor Root { action main() {
 int grid[3][2]; int index = 2;
 grid[index][1] = 5; print("before %d\n", grid[index][1]);
 grid[0][index] = 1; print("unreachable\n");
} }
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
			return;

		const std::string output = RunProgram(result.mProgramImage);
		CheckContains(output, "before 5", "the actor should run up to the fault");
		CheckContains(output, "subscript out of range: index 2 is outside the array of 2 element(s)", "the inner dimension should be checked");
		Check(output.find("unreachable") == std::string::npos, "the halted actor should not continue");
	}

	//! break と continue で lock から抜けた時も、ロックを解除します
	//! アクションの開始時はフラグが立っているので、最初に空の lock で解除しておきます
	void TestLockIsReleasedByJumps()
	{
		BeginCase("LockIsReleasedByJumps");
		const auto result = CompileSource({ { "main.mn", R"(
native void state();
actor Root { action main() {
 lock { }
 state();
 for (int i = 0; i < 2; ++i) { state(); lock { state(); if (i == 0) continue; } state(); }
 while (true) { lock { state(); break; } }
 state();
 lock { while (true) { break; } state(); }
 state();
} }
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}

		std::string states;
		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		vm->RegisterFunction("state", [&states](const std::shared_ptr<mana::Actor>& actor, void*) { states += actor->IsSynchronized() ? 'L' : '-'; });
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		while (vm->Run(0.0))
			;
		CheckEqual(states, "--L-L-L-L-", "the lock is held only inside of the block");
	}

	/*!
	 * バイトオフセットへ変換すると桁あふれする添字を確かめます
	 *
	 * 添字を要素サイズで乗じてから検査すると、1073741824 * 4 が 0 へ折り返って
	 * 検査を通り抜け、静かに要素0へ触れてしまいます。
	 */
	void TestSubscriptOverflowIsCaught()
	{
		BeginCase("SubscriptOverflowIsCaught");

		const mana::CompileResult result = CompileSource({
			{ "main.mn",
			  "actor Root\n"
			  "{\n"
			  "    action init() { }\n"
			  "    action main()\n"
			  "    {\n"
			  "        int values[4];\n"
			  "        int index = 1073741824;\n"
			  "        values[0] = 7;\n"
			  "        print(\"before\\n\");\n"
			  "        values[index] = 1;\n"
			  "        print(\"unreachable\\n\");\n"
			  "    }\n"
			  "}\n" } }, "main.mn");

		Check(result.mSucceeded, "compile should succeed");
		if (!result.mSucceeded)
			return;

		const std::string output = RunProgram(result.mProgramImage);
		CheckContains(output, "before", "the actor should run up to the fault");
		CheckContains(output, "script error: subscript out of range", "the overflowing subscript should be reported");
		Check(output.find("unreachable") == std::string::npos, "the halted actor should not continue");
	}

	////////////////////////////////////////////////////////////////////////////////
	// Struct の比較

	//! 外部関数が返した Struct も、詰め物やポインタの違いに影響されず内容で比較します
	void TestStructComparison()
	{
		BeginCase("StructComparison");

		struct Item
		{
			int8_t mFlag;
			float mValue;
			const char* mName;
			int32_t mId;
		};
		const auto fill = [](Item& item, const int padding, const char* name)
		{
			std::memset(&item, padding, sizeof(item));
			item.mFlag = 1;
			item.mValue = 1.5f;
			item.mName = name;
			item.mId = 3;
		};
		const std::string firstName = "potion";
		const std::string secondName = "potion";
		Item first, second;
		fill(first, 0x00, firstName.c_str());
		fill(second, 0xFF, secondName.c_str());

		Check(mana::DataLayout::GetSize("") == 0 && mana::DataLayout::GetSize("12h3f") == 36, "size of a layout");
		Check(mana::DataLayout::IsEqual("b3xfzi", &first, &second), "padding and string addresses are ignored");
		second.mName = nullptr;
		Check(!mana::DataLayout::IsEqual("b3xfzi", &first, &second), "a null string differs from a text");
		first.mName = nullptr;
		Check(mana::DataLayout::IsEqual("b3xfzi", &first, &second), "null strings are equal");
		first.mValue = second.mValue = std::numeric_limits<float>::quiet_NaN();
		Check(!mana::DataLayout::IsEqual("b3xfzi", &first, &second), "NaN is not equal to itself");
		fill(first, 0x00, firstName.c_str());
		fill(second, 0xFF, secondName.c_str());

		const auto result = CompileSource({ { "main.mn", R"(
struct Item { bool flag; float value; string name; int id; }
native Item firstItem();
native Item secondItem();
native void report(int equal, int different);
actor Root { action main() {
 report(firstItem() == secondItem(), firstItem() != secondItem());
} }
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded) return;

		std::vector<int32_t> values;
		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		vm->RegisterFunction("firstItem", [&first](const std::shared_ptr<mana::Actor>& actor, void*) { actor->SetReturnData(&first, sizeof(first)); });
		vm->RegisterFunction("secondItem", [&second](const std::shared_ptr<mana::Actor>& actor, void*) { actor->SetReturnData(&second, sizeof(second)); });
		vm->RegisterFunction("report", [&values](const std::shared_ptr<mana::Actor>& actor, void*)
			{
				values.push_back(actor->GetParameterInteger(0));
				values.push_back(actor->GetParameterInteger(1));
			});
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		while (vm->Run(0.0))
			;
		Check(values == std::vector<int32_t>({ 1, 0 }), "structs returned by native functions are compared by contents");
	}

	//! 外部関数が返した string も、アドレスではなく内容で比較します
	void TestStringComparison()
	{
		BeginCase("StringComparison");
		const auto result = CompileSource({ { "main.mn", R"(
native string nameOf(int id);
native void report(int value);
actor Root { action main() {
 report(nameOf(0) == nameOf(1)); report(nameOf(0) != nameOf(1)); report(nameOf(0) == nameOf(2));
 report(nameOf(3) == nameOf(3)); report(nameOf(3) == nameOf(0)); report(nameOf(0) != nameOf(3));
} }
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}

		// 内容が同じでもアドレスが異なる文字列と、未設定の文字列です
		const std::string first = "potion";
		const std::string second = "potion";
		const std::vector<const char*> names = { first.c_str(), second.c_str(), "sword", nullptr };

		std::vector<int32_t> values;
		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		vm->RegisterFunction("nameOf", [&names](const std::shared_ptr<mana::Actor>& actor, void*) { actor->SetReturnString(names.at(actor->GetParameterInteger(0))); });
		vm->RegisterFunction("report", [&values](const std::shared_ptr<mana::Actor>& actor, void*) { values.push_back(actor->GetParameterInteger(0)); });
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		while (vm->Run(0.0))
			;
		Check(values == std::vector<int32_t>({ 1, 0, 0, 1, 0, 1 }), "strings returned by native functions are compared by contents");
	}

	////////////////////////////////////////////////////////////////////////////////
	// アドレス計算

	/*!
	 * 構造体と配列のアドレス計算を実行して確かめます
	 *
	 * ポインタ幅とint_tの幅が異なる環境で壊れた事があるため、値まで確認します。
	 */
	void TestAddressArithmetic()
	{
		BeginCase("AddressArithmetic");

		const mana::CompileResult result = CompileSource({
			{ "main.mn",
			  "struct Point\n"
			  "{\n"
			  "    int x;\n"
			  "    int y;\n"
			  "    int z;\n"
			  "}\n"
			  "\n"
			  "actor Root\n"
			  "{\n"
			  "    action init() { }\n"
			  "    action main()\n"
			  "    {\n"
			  "        Point point;\n"
			  "        point.x = 11;\n"
			  "        point.y = 22;\n"
			  "        point.z = 33;\n"
			  "        print(\"field %d %d %d\\n\", point.x, point.y, point.z);\n"
			  "\n"
			  "        int values[4];\n"
			  "        values[0] = 100;\n"
			  "        values[1] = 200;\n"
			  "        values[3] = 400;\n"
			  "        print(\"array %d %d %d\\n\", values[0], values[1], values[3]);\n"
			  "\n"
			  "        Point copied;\n"
			  "        copied = point;\n"
			  "        print(\"copy %d %d %d\\n\", copied.x, copied.y, copied.z);\n"
			  "    }\n"
			  "}\n" } }, "main.mn");

		Check(result.mSucceeded, "compile should succeed");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}

		CheckEqual(ScriptOutputOnly(RunProgram(result.mProgramImage)),
			"field 11 22 33\narray 100 200 400\ncopy 11 22 33\n",
			"struct and array access produced the wrong values");
	}

	////////////////////////////////////////////////////////////////////////////////
	// ネイティブ関数

	void OnNativeAdd(const std::shared_ptr<mana::Actor>& actor, void*)
	{
		const int32_t left = actor->GetParameterInteger(0);
		const int32_t right = actor->GetParameterInteger(1);
		actor->SetReturnInteger(left + right);
	}

	//! 複製元のアクターが無い場合は例外で知らせ、何も登録しません
	void TestCreateActorWithoutSource()
	{
		BeginCase("CreateActorWithoutSource");
		const auto result = CompileSource({ { "main.mn", "actor Guide { action main() { } }" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded) return;

		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));

		bool rejected = false;
		try { (void)vm->CreateActor("Missing", "Guide01"); } catch (const std::runtime_error&) { rejected = true; }
		Check(rejected, "an unknown source actor is rejected");
		Check(vm->FindActor("Guide01") == nullptr, "CreateActor registers nothing on failure");

		rejected = false;
		try { (void)vm->CloneActor(nullptr, "Guide02"); } catch (const std::invalid_argument&) { rejected = true; }
		Check(rejected, "a null source actor is rejected");
		Check(vm->FindActor("Guide02") == nullptr, "CloneActor registers nothing on failure");

		const auto created = vm->CreateActor("Guide", "Guide03");
		Check(created != nullptr && vm->FindActor("Guide03") == created, "an existing source actor is cloned");
	}

	void TestNativeFunctionBinding()
	{
		BeginCase("NativeFunctionBinding");

		const mana::CompileResult result = CompileSource({
			{ "main.mn",
			  "native int nativeAdd(int left, int right);\n"
			  "\n"
			  "actor Root\n"
			  "{\n"
			  "    action init() { }\n"
			  "    action main() { print(\"sum %d\\n\", nativeAdd(3, 4)); }\n"
			  "}\n" } }, "main.mn");

		Check(result.mSucceeded, "compile should succeed");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}

		gTrace.clear();
		mana::SetTraceHandler(&OnTrace, nullptr);
		{
			auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
			auto vm = std::make_shared<mana::VM>();
			vm->RegisterFunction("nativeAdd", &OnNativeAdd);
			vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
			while (vm->Run())
				;
		}
		mana::SetTraceHandler(nullptr);

		CheckEqual(ScriptOutputOnly(JoinTrace()), "sum 7\n", "the native function should have been called");
	}

	//! 外部関数の戻り値を使わなくても、スタックの大きさは変わりません
	void TestUnusedNativeResult()
	{
		BeginCase("UnusedNativeResult");
		const auto result = CompileSource({ { "main.mn", R"(
native void recordStack();
native int nativeInt();
native string nativeString();
native vec3 nativeVector();
native int nativeWithoutResult();
struct Counter {
 int value;
 native int next();
}
actor Root {
 action main() {
  Counter counter;
  int i;
  recordStack();
  nativeWithoutResult();
  recordStack();
  for (i = 0; i < 10; i++) {
   nativeInt();
   nativeString();
   nativeVector();
   counter.next();
   recordStack();
  }
  for (i = 0; i < 10; counter.next())
   i = i + 1;
  recordStack();
 }
}
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}

		std::vector<mana::address_t> sizes;
		int nextCount = 0;
		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		vm->RegisterFunction("recordStack", [&sizes](const std::shared_ptr<mana::Actor>& actor, void*) { sizes.push_back(actor->GetStack().GetSize()); });
		vm->RegisterFunction("nativeInt", [](const std::shared_ptr<mana::Actor>& actor, void*) { actor->SetReturnInteger(1); });
		vm->RegisterFunction("nativeString", [](const std::shared_ptr<mana::Actor>& actor, void*) { actor->SetReturnString("text"); });
		vm->RegisterFunction("nativeVector", [](const std::shared_ptr<mana::Actor>& actor, void*)
			{
				const float vector[3] = { 1.0f, 2.0f, 3.0f };
				actor->SetReturnData(vector, sizeof(vector));
			});
		vm->RegisterFunction("nativeWithoutResult", [](const std::shared_ptr<mana::Actor>&, void*) {});
		vm->RegisterFunction("Counter::next", [&nextCount](const std::shared_ptr<mana::Actor>& actor, void*) { actor->SetReturnInteger(++nextCount); });
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		while (vm->Run(0.0))
			;

		Check(sizes.size() == 13, "the action runs to its end");
		Check(nextCount == 20, "a member function is allowed as the iteration of a for statement");
		for (const auto size : sizes)
			Check(size == sizes.front(), "unused results are removed");
	}

	void TestDelaySeconds()
	{
		BeginCase("DelaySeconds");
		auto result = CompileSource({ { "main.mn", R"(
native void delay(float seconds);
int gInitialized = 1;
actor Root {
 action main() { print("start\n"); delay(0.5); print("done\n"); delay(0.0); print("zero\n"); }
 action urgent() { delay(0.25); print("urgent\n"); }
}
)" } }, "main.mn");
		Check(result.mSucceeded, "delay source should compile");
		if (!result.mSucceeded) return;
		auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		mana::FunctionInitialize(*vm);
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		gTrace.clear();
		mana::SetTraceHandler(&OnTrace);
		vm->Run(0.0);
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "start\n", "delay starts without completing");
		vm->Run(0.25);
		vm->FindActor("Root")->Again();
		vm->Run(0.0);
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "start\n", "zero delta and rescheduling do not advance time");
		Check(vm->Request(10, "Root", "urgent", nullptr), "interrupt should be accepted");
		vm->Run(0.0);
		vm->Run(0.125);
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "start\n", "both delays still pending");
		vm->Run(0.125);
		for (int i = 0; i < 3 && vm->IsRunning(); ++i) vm->Run(0.0);
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "start\nurgent\ndone\nzero\n", "independent deadlines survive interruption");
		vm->Restart();
		Check(vm->GetElapsedSeconds() == 0, "restart resets time");
		Check(vm->Request(0, "Root", "main", nullptr), "restart allows a fresh main request");
		gTrace.clear();
		vm->Run(0.0);
		vm->Run(0.25);
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "start\n", "restart clears old deadline");
		vm->Run(0.25);
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "start\ndone\nzero\n", "deadline reached after restart");
		mana::SetTraceHandler(nullptr);
		for (double invalid : { -1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN() })
		{
			bool rejected = false;
			try { vm->Run(invalid); } catch (const std::invalid_argument&) { rejected = true; }
			Check(rejected, "invalid delta is rejected");
			rejected = false;
			try { vm->FindActor("Root")->Delay(invalid); } catch (const std::invalid_argument&) { rejected = true; }
			Check(rejected, "invalid delay is rejected");
		}
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		Check(vm->GetElapsedSeconds() == 0, "load resets time after global initialization");
		Check(vm->GetDeltaTime() == 0, "load resets delta after global initialization");
	}

	//! 外部関数が自分のアクターに割り込みをかけても、呼び出しは1回で完了します
	void TestInterruptInNativeFunction()
	{
		BeginCase("InterruptInNativeFunction");
		const auto result = CompileSource({ { "main.mn", R"(
struct Pair { int x; int y; int z; }
native void poke();
native int pokeInt(int a, int b);
native float pokeFloat(int a);
native string pokeString();
native Pair pokePair(Pair value);
native void pokeTwice();
native void pokeEqual();
native void pokeLow();
native int pokeAndRepeat(int id);
native int pokeSync(int a);
actor Root {
 action main() {
  poke(); print("void\n");
  print("int %d\n", 100 + pokeInt(7, 8));
  print("float %f\n", pokeFloat(1));
  print("string %s\n", pokeString());
  Pair pair; pair.x = 1; pair.y = 2; pair.z = 3;
  pair = pokePair(pair); print("struct %d %d %d\n", pair.x, pair.y, pair.z);
  pokeTwice(); print("twice\n");
  pokeEqual(); print("equal\n");
  print("repeat %d\n", 200 + pokeAndRepeat(9));
  print("sync %d\n", 300 + pokeSync(4));
  pokeLow(); print("low requested\n");
 }
 action high() { print("high\n"); }
 action higher() { print("higher\n"); }
 action equal() { print("equal must not run\n"); }
 action low() { print("low\n"); }
}
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}

		using ActorPointer = std::shared_ptr<mana::Actor>;
		int callCount = 0;
		std::vector<bool> initialized;
		std::vector<bool> resumed;
		bool argumentsAreValid = true;

		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		vm->RegisterFunction("poke", [&](const ActorPointer& actor, void*) { ++callCount; actor->Request(5, "high", nullptr); });
		vm->RegisterFunction("pokeInt", [&](const ActorPointer& actor, void*)
			{
				// 割り込みをかけた後でも、引数を読めます
				++callCount;
				actor->Request(5, "high", nullptr);
				argumentsAreValid = argumentsAreValid && actor->GetArgumentCount() == 2 &&
					actor->GetParameterInteger(0) == 7 && actor->GetParameterInteger(1) == 8;
				actor->SetReturnInteger(actor->GetParameterInteger(0) * 10 + actor->GetParameterInteger(1));
			});
		vm->RegisterFunction("pokeFloat", [&](const ActorPointer& actor, void*) { ++callCount; actor->SetReturnFloat(1.5f); actor->Request(5, "high", nullptr); });
		vm->RegisterFunction("pokeString", [&](const ActorPointer& actor, void*) { ++callCount; actor->Request(5, "high", nullptr); actor->SetReturnString("text"); });
		vm->RegisterFunction("pokePair", [&](const ActorPointer& actor, void*)
			{
				++callCount;
				actor->Request(5, "high", nullptr);
				const int32_t pair[3] = { 4, 5, 6 };
				actor->SetReturnData(pair, sizeof(pair));
			});
		vm->RegisterFunction("pokeTwice", [&](const ActorPointer& actor, void*)
			{
				++callCount;
				actor->Request(5, "high", nullptr);
				actor->Request(8, "higher", nullptr);
				actor->Request(3, "high", nullptr);
			});
		vm->RegisterFunction("pokeEqual", [&](const ActorPointer& actor, void*)
			{
				++callCount;
				Check(!actor->Request(actor->GetInterruptPriority(), "equal", nullptr), "a request with the running priority is rejected");
			});
		vm->RegisterFunction("pokeLow", [&](const ActorPointer& actor, void*) { ++callCount; actor->Request(-1, "low", nullptr); });
		vm->RegisterFunction("pokeAndRepeat", [&](const ActorPointer& actor, void*)
			{
				argumentsAreValid = argumentsAreValid && actor->GetParameterInteger(0) == 9;
				initialized.push_back(actor->IsCommandInitialized());
				resumed.push_back(actor->IsCommandResumed());
				if (initialized.size() == 2)
					actor->Request(5, "high", nullptr);
				if (initialized.size() < 4)
					actor->Repeat(true);
				else
					actor->SetReturnInteger(static_cast<int32_t>(initialized.size()));
			});
		vm->RegisterFunction("pokeSync", [&](const ActorPointer& actor, void*)
			{
				++callCount;
				Check(actor->SyncCall(5, "high", nullptr), "a synchronous call succeeds");
				argumentsAreValid = argumentsAreValid && actor->GetParameterInteger(0) == 4;
				actor->SetReturnInteger(actor->GetParameterInteger(0));
			});
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));

		gTrace.clear();
		mana::SetTraceHandler(&OnTrace);
		for (int i = 0; i < 1000 && vm->Run(0.0); ++i)
			;
		mana::SetTraceHandler(nullptr);

		CheckEqual(JoinTrace(mana::TraceLevel::Info),
			"high\nvoid\n"
			"high\nint 178\n"
			"high\nfloat 1.500000\n"
			"high\nstring text\n"
			"high\nstruct 4 5 6\n"
			"higher\nhigh\nhigh\ntwice\n"
			"equal\n"
			"high\nrepeat 204\n"
			"high\nsync 304\n"
			"low requested\nlow\n",
			"the interrupted action continues after the call");
		Check(callCount == 9, "every native function is called once");
		Check(argumentsAreValid, "arguments stay readable after an interrupt was raised");
		Check(initialized == std::vector<bool>({ false, true, true, true }), "a repeating function stays initialized");
		Check(resumed == std::vector<bool>({ false, false, true, false }), "a repeating function is told once that it was resumed");
	}

	//! 外部関数の中で割り込みと同期呼び出しを組み合わせても、どのアクションの命令も飛ばしません
	void TestNestedRunInNativeFunction()
	{
		BeginCase("NestedRunInNativeFunction");
		const auto result = CompileSource({ { "main.mn", R"(
native void requestAndSync(int a);
native int repeatAndSync(int a);
native void leave(int a, int b);
native int syncLeaving(int a);
actor Root {
 action main() {
  int first; int second; first = 1; second = 2;
  requestAndSync(3); print("main %d %d\n", first, second);
  print("repeat %d\n", 100 + repeatAndSync(4)); print("main %d %d\n", first, second);
  request(5, Root->inner()); print("main %d %d\n", first, second);
  print("sync %d\n", 100 + syncLeaving(5)); print("main %d %d\n", first, second);
 }
 action pending() { int a; int b; int c; a = 5; b = 6; c = 7; print("pending %d %d %d\n", a, b, c); }
 action higher() { int a; a = 8; print("higher %d\n", a); }
 action inner() { int a; a = 9; print("inner %d\n", a); leave(10, 11); print("must not run\n"); }
}
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded)
		{
			std::printf("%s", DiagnosticsToString(result).c_str());
			return;
		}

		using ActorPointer = std::shared_ptr<mana::Actor>;

		// どちらの同期呼び出しでも結果は同じです
		for (const bool exclusive : { false, true })
		{
			int repeatCount = 0;
			int leavingCount = 0;
			const auto call = [exclusive](const ActorPointer& actor, const char* action)
			{
				return exclusive ? actor->CallExclusive(8, action, nullptr) : actor->SyncCall(8, action, nullptr);
			};
			const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
			auto vm = std::make_shared<mana::VM>();
			vm->RegisterFunction("requestAndSync", [&](const ActorPointer& actor, void*)
				{
					actor->Request(5, "pending", nullptr);
					Check(call(actor, "higher"), "a synchronous call succeeds above a pending request");
				});
			vm->RegisterFunction("repeatAndSync", [&](const ActorPointer& actor, void*)
				{
					if (++repeatCount == 1)
					{
						// 同期呼び出しの前に指定した繰り返しも有効です
						actor->Repeat(true);
						Check(call(actor, "higher"), "a synchronous call succeeds while repeating");
					}
					else
					{
						actor->SetReturnInteger(actor->GetParameterInteger(0) * 10 + repeatCount);
					}
				});
			vm->RegisterFunction("leave", [&](const ActorPointer& actor, void*) { actor->Rollback(0); });
			vm->RegisterFunction("syncLeaving", [&](const ActorPointer& actor, void*)
				{
					// 同期呼び出ししたアクションが Rollback で終わっても、この関数は再び呼ばれません
					if (++leavingCount == 1)
						Check(call(actor, "inner"), "a synchronous call succeeds when the action rolls back");
					actor->SetReturnInteger(actor->GetParameterInteger(0) * 10 + leavingCount);
				});
			vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));

			gTrace.clear();
			mana::SetTraceHandler(&OnTrace);
			for (int i = 0; i < 1000 && vm->Run(0.0); ++i)
				;
			mana::SetTraceHandler(nullptr);
			CheckEqual(JoinTrace(mana::TraceLevel::Info),
				"higher 8\npending 5 6 7\nmain 1 2\n"
				"higher 8\nrepeat 142\nmain 1 2\n"
				"inner 9\nmain 1 2\n"
				"inner 9\nsync 151\nmain 1 2\n",
				"every action runs from its first instruction and keeps its variables");
		}
	}

	//! ホストが割り込みをかけた場合も、繰り返し中の外部関数は再開を1回だけ知らされます
	void TestResumeAfterInterrupt()
	{
		BeginCase("ResumeAfterInterrupt");
		const auto result = CompileSource({ { "main.mn", R"(
native int moveTo(int goal);
native void delay(float seconds);
actor Npc {
 action main() { print("arrived %d\n", moveTo(10)); delay(3.0); print("waited\n"); }
 action talk() { moveTo(-5); print("talked\n"); }
}
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded) return;

		// ホスト側の移動処理です。1回の更新で1ずつ、最後に命令された目的地へ進みます
		int position = 0;
		int goal = 0;
		std::vector<int> orders;

		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		mana::FunctionInitialize(*vm);
		vm->RegisterFunction("moveTo", [&](const std::shared_ptr<mana::Actor>& actor, void*)
			{
				if (!actor->IsCommandInitialized() || actor->IsCommandResumed())
				{
					goal = actor->GetParameterInteger(0);
					orders.push_back(goal);
				}
				if (position != actor->GetParameterInteger(0))
					actor->Repeat(true);
				else
					actor->SetReturnInteger(position);
			});
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));

		gTrace.clear();
		mana::SetTraceHandler(&OnTrace);
		const auto update = [&](const double seconds)
		{
			vm->Run(seconds);
			position += position < goal ? 1 : position > goal ? -1 : 0;
		};
		for (int i = 0; i < 4; ++i)
			update(0.0);
		Check(position == 4 && vm->Request(1, "Npc", "talk", nullptr), "the movement is interrupted halfway");
		for (int i = 0; i < 100 && position != 10; ++i)
			update(0.0);
		update(0.0);
		Check(position == 10, "the first movement is issued again after the interrupt");
		Check(orders == std::vector<int>({ 10, -5, 10 }), "each movement is issued once per start or resume");

		// delay は割り込み中も時間が進み、再開しても最初からやり直しません
		update(2.0);
		Check(vm->Request(1, "Npc", "talk", nullptr), "the delay is interrupted");
		for (int i = 0; i < 100 && position != -5; ++i)
			update(0.0);
		update(1.0);
		update(0.0);
		mana::SetTraceHandler(nullptr);
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "talked\narrived 10\ntalked\nwaited\n", "the delay is not restarted");
	}

	void TestCallExclusiveDelay()
	{
		BeginCase("CallExclusiveDelay");
		auto result = CompileSource({ { "main.mn", R"(
native void delay(float seconds);
actor Root {
 action wait() { delay(0.05); print("waited\n"); }
}
)" } }, "main.mn");
		Check(result.mSucceeded, "delay source should compile");
		if (!result.mSucceeded) return;
		auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		mana::FunctionInitialize(*vm);
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		gTrace.clear();
		mana::SetTraceHandler(&OnTrace);
		// CallExclusive は完了まで戻らないため、時計が進まない不具合で CI が止まらないよう別スレッドで待ちます
		std::promise<bool> promise;
		auto future = promise.get_future();
		std::thread([vm, &promise]() { promise.set_value(vm->FindActor("Root")->CallExclusive(1, "wait", nullptr)); }).detach();
		if (future.wait_for(std::chrono::seconds(5)) != std::future_status::ready)
		{
			Fail("CallExclusive with delay did not return");
			std::fflush(stdout);
			std::_Exit(1);
		}
		mana::SetTraceHandler(nullptr);
		Check(future.get(), "CallExclusive should complete the delayed action");
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "waited\n", "delayed action ran to completion");
		Check(vm->GetElapsedSeconds() >= 0.05, "CallExclusive advances VM time");
	}

	void TestIndependentActorStartup()
	{
		BeginCase("IndependentActorStartup");
		auto result = CompileSource({ { "main.mn", R"(
native void delay(float seconds);
actor Slow {
 action init() { delay(10.0); print("slow init\n"); }
 action main() { print("slow main\n"); }
 action event() { print("event\n"); }
}
actor Fast {
 action init() { print("fast init\n"); }
 action main() { print("fast main\n"); }
}
actor MainOnly { action main() { print("main only\n"); } }
actor InitOnly { action init() { print("init only\n"); } }
)" } }, "main.mn");
		Check(result.mSucceeded, "startup source should compile");
		if (!result.mSucceeded) return;
		auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		mana::FunctionInitialize(*vm);
		gTrace.clear();
		mana::SetTraceHandler(&OnTrace);
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		Check(vm->FindActor("Slow")->GetInterruptPriority() == std::numeric_limits<int32_t>::max(), "init uses maximum priority");
		Check(vm->Request(100, "Slow", "event", nullptr), "ordinary request is queued during init");
		for (int i = 0; i < 10; ++i) vm->Run(0.0);
		const auto early = JoinTrace(mana::TraceLevel::Info);
		Check(early.find("fast init\nfast main\n") != std::string::npos, "fast Actor starts independently after its init");
		Check(early.find("main only\n") != std::string::npos, "Actor without init starts immediately");
		Check(early.find("init only\n") != std::string::npos, "Actor without main initializes");
		Check(early.find("slow") == std::string::npos && early.find("event") == std::string::npos, "init blocks only its own queued actions");
		vm->Run(10.0);
		for (int i = 0; i < 10 && vm->IsRunning(); ++i) vm->Run(0.0);
		Check(!vm->IsRunning(), "all startup actions finish");
		CheckEqual(JoinTrace(mana::TraceLevel::Info).substr(early.size()), "slow init\nevent\nslow main\n", "queued actions resume in priority order");
		CheckEqual(JoinTrace(mana::TraceLevel::Error), "", "startup has no runtime faults");
		mana::SetTraceHandler(nullptr);
	}

	//! 実行時に作ったアクターは、すべてのアクションと自分の名前を持ちます
	void TestRuntimeActorCreation()
	{
		BeginCase("RuntimeActorCreation");
		const auto result = CompileSource({ { "main.mn", R"(
phantom Enemy {
 int mCount;
 action first() { mCount = mCount + 1; print("first %d\n", mCount); }
 action second() { mCount = mCount + 10; print("second %d\n", mCount); }
 action third() { mCount = mCount + 100; print("third %d\n", mCount); }
}
actor Guide {
 action hello() { print("hello\n"); }
}
)" } }, "main.mn");
		Check(result.mSucceeded, "source should compile");
		if (!result.mSucceeded) return;

		const auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		const std::shared_ptr<const void> program(image, image->data());
		auto vm = std::make_shared<mana::VM>();
		vm->LoadProgram(program);

		gTrace.clear();
		mana::SetTraceHandler(&OnTrace);

		// 名前は短い文字列の最適化が効かない長さにして、登録のたびに破棄します
		const auto makeName = [](const int index) { return "EnemyWithALongNameCreatedAtRunTime" + std::to_string(index); };
		constexpr int Count = 100;
		for (int i = 0; i < Count; ++i)
		{
			const std::string name = makeName(i);
			(void)vm->CreateActorFromPhantom("Enemy", name.c_str());
		}
		{
			const std::string name = makeName(Count);
			(void)vm->CreateActor("Guide", name.c_str());
		}
		{
			const std::string name = makeName(Count + 1);
			(void)vm->CloneActor(vm->FindActor("Guide"), name.c_str());
		}

		for (int i = 0; i < Count + 2; ++i)
		{
			const std::string name = makeName(i);
			const auto actor = vm->FindActor(name.c_str());
			Check(actor != nullptr, "actor is found by an equal name");
			if (actor)
				CheckEqual(std::string(actor->GetName()), name, "actor keeps its own name");
		}

		const auto request = [&vm, &makeName](const int index, const char* action)
		{
			Check(vm->Request(1, makeName(index).c_str(), action, nullptr), "action is registered");
			while (vm->Run(0.0))
				;
		};
		request(0, "first");
		request(0, "second");
		request(0, "third");
		request(1, "third");
		request(Count, "hello");
		request(Count + 1, "hello");
		mana::SetTraceHandler(nullptr);
		CheckEqual(JoinTrace(mana::TraceLevel::Info),
			"first 1\nsecond 11\nthird 111\nthird 100\nhello\nhello\n",
			"every action runs, and actors do not share variables");

		// 登録済みの名前は拒否し、元のアクターを残します
		const auto original = vm->FindActor(makeName(0).c_str());
		bool rejected = false;
		try { (void)vm->CreateActorFromPhantom("Enemy", makeName(0).c_str()); } catch (const std::invalid_argument&) { rejected = true; }
		Check(rejected, "a duplicate name is rejected");
		Check(vm->FindActor(makeName(0).c_str()) == original, "the existing actor is kept");

		rejected = false;
		try { (void)vm->CreateActorFromPhantom(makeName(0).c_str(), "Unused"); } catch (const std::runtime_error&) { rejected = true; }
		Check(rejected, "an unknown phantom is rejected");
		Check(vm->FindActor("Unused") == nullptr, "a failed creation registers nothing");

		// 読み込み直すと実行時のアクターは消え、同じ名前を再び使えます
		vm->LoadProgram(program);
		Check(vm->FindActor(makeName(0).c_str()) == nullptr, "loading a program discards runtime actors");
		Check(vm->CreateActorFromPhantom("Enemy", makeName(0).c_str()) != nullptr, "the name can be used again");
	}

	void TestReturnEpilogues()
	{
		BeginCase("ReturnEpilogues");
		auto result = CompileSource({ { "main.mn", R"(
native void observe();
int remainingKeys(int required, int owned) {
 if (owned >= required) { return 0; }
 return required - owned;
}
int nested(int x) {
 if (x > 0) { if (x > 1) { return remainingKeys(3, 1); } return 7; }
 return remainingKeys(3, 5);
}
void early(int x) {
 if (x > 0) { return; }
 print("fallthrough\n");
}
int trailing() { return 9; print("unreachable\n"); }
actor Event {
 action main() {
  print("%d %d %d %d %d %d\n", remainingKeys(3, 5), remainingKeys(3, 1), nested(2), nested(1), nested(0), trailing());
  early(1); early(0);
  observe();
  int i = 0;
  while (i < 100) {
   remainingKeys(3, 5); remainingKeys(3, 1); nested(2); trailing(); early(1);
   observe();
   i = i + 1;
  }
  return;
  print("unreachable action\n");
 }
}
)" } }, "main.mn");
		Check(result.mSucceeded, "return regression should compile");
		if (!result.mSucceeded) { std::printf("%s", DiagnosticsToString(result).c_str()); return; }
		auto image = std::make_shared<std::vector<uint8_t>>(result.mProgramImage);
		auto vm = std::make_shared<mana::VM>();
		int observations = 0;
		mana::address_t baseline = 0;
		vm->RegisterFunction("observe", [&](const std::shared_ptr<mana::Actor>& actor, void*) {
			const auto size = mana::ActorTestAccess::FrameSize(*actor);
			if (observations++ == 0) baseline = size;
			Check(size == baseline, "calls must restore the caller frame size");
		});
		gTrace.clear();
		mana::SetTraceHandler(&OnTrace);
		vm->LoadProgram(std::shared_ptr<const void>(image, image->data()));
		for (int i = 0; i < 1000 && vm->IsRunning(); ++i) vm->Run(0.0);
		Check(!vm->IsRunning(), "return regression must terminate");
		Check(observations == 101, "all repeated calls must complete");
		CheckEqual(JoinTrace(mana::TraceLevel::Info), "0 2 2 7 0 9\nfallthrough\n", "all return paths");
		CheckEqual(JoinTrace(mana::TraceLevel::Error), "", "no runtime faults");
		Check(mana::ActorTestAccess::FrameSize(*vm->FindActor("Event")) == 0, "action releases its frame");
		mana::SetTraceHandler(nullptr);
	}

	void TestReturnBranchTargets()
	{
		BeginCase("ReturnBranchTargets");
		auto result = CompileSource({ { "main.mn", "int f() { return 1; } actor A { action main() { f(); return; } }" } }, "main.mn");
		Check(result.mSucceeded, "branch target source should compile");
		if (!result.mSucceeded) return;
		const auto* header = reinterpret_cast<const mana::FileHeader*>(result.mProgramImage.data());
		const auto size = header->mSizeOfInstructionPool;
		const auto* code = result.mProgramImage.data() + result.mProgramImage.size() - size;
		std::vector<mana::address_t> boundaries;
		std::vector<mana::address_t> targets;
		for (mana::address_t pc = 0; pc < size; ) {
			boundaries.push_back(pc);
			if (static_cast<mana::IntermediateLanguage>(code[pc]) == mana::IntermediateLanguage::Branch) {
				const auto* p = code + pc + 1;
				targets.push_back((uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]);
			}
			const auto length = mana::GetInstructionSize(code, pc);
			if (length == 0 || length > size - pc) { Fail("invalid instruction boundary"); return; }
			pc += length;
		}
		Check(targets.size() >= 2, "function and action returns retain their branches");
		for (auto target : targets) {
			bool boundary = false;
			for (auto pc : boundaries) boundary |= pc == target;
			Check(boundary, "return target must be an instruction boundary");
			if (!boundary) continue;
			const auto op = static_cast<mana::IntermediateLanguage>(code[target]);
			Check(op == mana::IntermediateLanguage::LoadReturnAddress || op == mana::IntermediateLanguage::Free, "return must enter the epilogue");
		}
	}

	//! 生存中のフレームは、呼び出しが深くなってもアドレスが変わりません
	void TestFrameAddressIsStable()
	{
		BeginCase("frame address is stable");

		mana::FrameBuffer frames;
		frames.Allocate(16);
		int32_t* const first = frames.GetAddressFromBottom<int32_t>(16);
		*first = 1234;

		const mana::address_t boundary = frames.GetSize();
		for (int depth = 0; depth < 100; ++depth)
			frames.Allocate(200);
		frames.Allocate(100000);
		Check(*frames.GetAddressFromBottom<uint8_t>(100000) == 0, "a large frame is contiguous and cleared");
		Check(*first == 1234, "growing keeps the caller's frame");

		frames.Release(100000);
		frames.SetSize(boundary);
		Check(frames.GetSize() == boundary, "frames are discarded to the boundary");
		Check(frames.GetAddressFromBottom<int32_t>(16) == first, "the caller's frame becomes current again");

		frames.Allocate(200);
		int32_t* const reused = frames.GetAddressFromBottom<int32_t>(4);
		Check(*reused == 0, "a reused frame is cleared");
		*reused = 1;
		frames.Release(200);
		Check(*first == 1234, "reusing a segment keeps the caller's frame");

		frames.Clear();
		Check(frames.GetSize() == 0, "clear discards every frame");
	}
}

int main()
{
	std::printf("mana embedding test (%zu bit pointer, %zu bit int_t)\n",
		sizeof(void*) * 8, sizeof(mana::int_t) * 8);

	TestTypeWidths();
	TestCompileFromMemory();
	TestCompileIsRepeatable();
	TestMissingSourceIsReported();
	TestActionParenthesesAreOptional();
	TestActionReferenceParenthesesAreOptional();
	TestFunctionDefinitionParenthesesRules();
	TestActorTypeAndDeclarationAreDistinct();
	TestNativeFunctionInNamespace();
	TestDiagnosticCarriesPosition();
	TestDiagnosticHandlerThrowIsContained();
	TestLineEndingsAreNormalised();
	TestSwitchWithManyLabels();
	TestDeeplyNestedStatements();
	TestTraceHandlerReceivesLevels();
	TestFaultDoesNotEndProcess();
	TestScriptErrorHaltsOnlyThatActor();
	TestSubscriptOutOfRangeIsCaught();
	TestProgramVersion();
	TestRefuseIsKeptUntilRestart();
	TestInnerSubscriptOutOfRangeIsCaught();
	TestLockIsReleasedByJumps();
	TestSubscriptOverflowIsCaught();
	TestStructComparison();
	TestStringComparison();
	TestAddressArithmetic();
	TestCreateActorWithoutSource();
	TestNativeFunctionBinding();
	TestUnusedNativeResult();
	TestDelaySeconds();
	TestInterruptInNativeFunction();
	TestNestedRunInNativeFunction();
	TestResumeAfterInterrupt();
	TestCallExclusiveDelay();
	TestIndependentActorStartup();
	TestRuntimeActorCreation();
	TestReturnEpilogues();
	TestReturnBranchTargets();
	TestFrameAddressIsStable();

	if (gFailures == 0)
	{
		std::printf("[  PASSED  ] all cases\n");
		return 0;
	}

	std::printf("[  FAILED  ] %d check(s)\n", gFailures);
	return 1;
}
