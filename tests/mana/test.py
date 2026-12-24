# -*- coding: utf-8 -*-
#
# mana (compiler)
#
# @file		test.py
# @brief	Script files related to testing
# @detail	This file is a script file about testing.
# @author	Shun Moriya
# @date		2017-
#

import glob
import subprocess
import os
import sys

if len(sys.argv) < 2:
	print('usage: python test.py <path to mana executable>', file=sys.stderr)
	print('  e.g. python test.py ../../build/mana', file=sys.stderr)
	print('  or run every suite with: ctest --test-dir build --output-on-failure', file=sys.stderr)
	sys.exit(2)
MANA = os.path.abspath(sys.argv[1])

# テストスクリプトは相対パスで渡すので、どこから起動されてもこのディレクトリで実行します
os.chdir(os.path.dirname(os.path.abspath(__file__)))
print("pwd:" + os.getcwd())

# コンパイルエラー時の終了コードです。クラッシュ（Windowsでは0xC0000005など）と区別する為に厳密に比較します
COMPILE_ERROR_EXIT_CODE = 1

Result = 0
Tested = set()

################################################################################
def run(command):
	cp = subprocess.run(command, capture_output=True, text=True, errors="ignore")
	cp.stdout = cp.stdout.replace('\r\n', '\n')
	cp.stderr = cp.stderr.replace('\r\n', '\n')
	return cp

def report_failure(cp, *reasons):
	print(" ... Failed")
	if cp.returncode < 0:
		print(f"Process killed by signal {-cp.returncode}")
	else:
		print(f"Process exited with code {cp.returncode}")
	for reason in reasons:
		print(reason)
	print('stdout :')
	print(cp.stdout)
	print('stderr :')
	print(cp.stderr)
	global Result
	Result += 1

def remove_generated_files(argument):
	for extension in ('.h', '.md'):
		path = os.path.splitext(argument)[0] + extension
		if os.path.exists(path):
			os.remove(path)

################################################################################
# コマンドラインのスイッチだけを試します
def option(argument, expected_prefix):
	print('option test: ' + MANA + ' ' + argument, end='')
	cp = run([MANA, argument])
	if cp.returncode == 0 and cp.stdout.startswith(expected_prefix):
		print(" ... Success")
	else:
		report_failure(cp, f"expected stdout to start with: {expected_prefix!r}")

################################################################################
# コンパイルと実行が成功し、標準出力が期待値と完全に一致する事を確かめます。
# 何も出力しないスクリプトは expected を省略します（空出力を確かめます）。
# -t と --debug で型宣言ヘッダーとダンプが生成される事も確かめます。
def success(argument, expected=''):
	Tested.add(argument)
	print('success test: ' + MANA + ' ' + argument, end='')
	remove_generated_files(argument)
	cp = run([MANA, argument, "-t", "--debug"])
	reasons = []
	if cp.returncode != 0:
		reasons.append('expected exit code 0')
	if cp.stdout != expected:
		reasons.append(f"expected stdout: {expected!r}")
	for extension in ('.h', '.md'):
		path = os.path.splitext(argument)[0] + extension
		if not os.path.isfile(path) or os.path.getsize(path) == 0:
			reasons.append(f"missing generated file: {path}")
	if reasons:
		report_failure(cp, *reasons)
	else:
		print(" ... Success")

################################################################################
# コンパイルエラーになり、期待する診断が出力される事を確かめます
def fail(argument, error_message):
	Tested.add(argument)
	print('fail test: ' + MANA + ' ' + argument, end='')
	cp = run([MANA, argument])
	reasons = []
	if cp.returncode != COMPILE_ERROR_EXIT_CODE:
		reasons.append(f"expected exit code {COMPILE_ERROR_EXIT_CODE}")
	if error_message not in cp.stdout and error_message not in cp.stderr:
		reasons.append(f"missing diagnostic: {error_message}")
	if reasons:
		report_failure(cp, *reasons)
	else:
		print(" ... Success")

################################################################################
option('--copyright', 'mana - Copyright (C) 2016-')
option('--version', 'mana ')
option('--help', 'usage:mana')
success('TestActionRefExpression.mn')
success('TestActor01.mn',
	'TestActor1::init\n'
	'TestActor1::main\n'
	'TestActor1::talk\n'
	'TestActor2::talk\n'
	'TestActor2::talk\n')
success('TestActorMemberVariable.mn', 'door opened: 1 count: 1\n')
success('TestBool01.mn', 'success\n')
success('TestArrayMultidimensional.mn',
	'global: 0 3 10 23\n'
	'cube: 3 20 100 123\n'
	'static: 2.500000\n'
	'argument: 20\n'
	'row: 3 4 10\n'
	'copy: 40 10 3\n'
	'struct: 3 9 1 0\n'
	'string: deep\n'
	'actor: ok\n'
	'locals: 1\n')
fail('TestArrayMultidimensionalRange.mn', 'subscript range over')
fail('TestArrayMultidimensionalRow.mn', 'array size unmatched')
fail('TestArraySubscriptType.mn', 'non-integer expression used as subscript')
success('TestAssignmentValue.mn',
	'postfix 6 5 5 6\n'
	'prefix 6 6 5 5\n'
	'chain 3 3 3 0 -3 6\n'
	'global 2 1\n'
	'char 44 44 127 -128\n'
	'short 4464 4464\n'
	'float 2.750000 0.500000 2\n'
	'string abc abc\n'
	'array 3 7 8 9\n'
	'index index index 10 10 10\n'
	'index index index -128 -56\n'
	'struct 4 6 4 6 7 7 8\n'
	'while 1 while 2 while 3 2 if 0 switch 1 5 5\n'
	'count 2 0\n'
	'count 5 1\n')
fail('TestAssignmentCondition.mn', "can't assign expression in condition")
fail('TestAssignmentTarget.mn', 'cannot assign to an expression that is not a variable')
fail('TestAssignmentTargetActor.mn', 'cannot assign to an expression that is not a variable')
success('TestAwaitInFunction.mn',
	'talk\n'
	'returned 3\n'
	'started\n'
	'talk\n')
success('TestCompare.mn',
	'255 300: 110001\n'
	'300 255: 001101\n'
	'256 256: 010110\n'
	'300 300: 010110\n'
	'65536 65536: 010110\n'
	'65536 1: 001101\n'
	'-1 -1: 010110\n'
	'-300 300: 110001\n'
	'300 -300: 001101\n'
	'0 0: 010110\n'
	'010110\n'
	'110001\n'
	'001101\n'
	'010110\n'
	'if: ok\n'
	'logical: 010\n'
	'for: 300\n'
	'while: 1000\n')
fail('TestConstantDivideByZero.mn', 'division by zero in constant expression')
fail('TestConstDeclInvalidAssign.mn', 'cannot assign to const')
fail('TestConstDeclInvalidCall.mn', 'constant expression')
fail('TestConstDeclInvalidDefine.mn', 'syntax error')
fail('TestConstDeclInvalidType.mn', 'incompatible type')
success('TestConditionalOperator.mn',
	'int: 10 20\n'
	'global: 30\n'
	'nested: many one none\n'
	'inside: 120\n'
	'logical: 1\n'
	'bool: 1\n'
	'float: 1.500000 1.000000\n'
	'argument: 1.500000\n'
	'rounded: 7\n'
	'struct: 1 3\n'
	'left 1\n'
	'right 2\n'
	'guide\n'
	'keeper\n')
fail('TestConditionalOperatorMismatch.mn', 'incompatible type of operand')
success('TestConstDeclOk.mn', '1 3 3 4\n')
success('TestConstant01.mn')
success('TestConstantString.mn',
	'print: Hello Hello Mana []\n'
	'local: local\n'
	'global: Hello\n'
	'variable: Hello\n'
	'assigned: Mana\n'
	'argument: [Hello][local]\n'
	'return: Hello Mana\n'
	'member: Mana Hello\n'
	'locals: 1\n')
success('TestExtendAfterMember.mn')
success('TestExtendNamespaceResolution.mn')
success('TestForwardReferenceUsing.mn')
success('TestForwardUsingActor.mn')
success('TestForwardUsingNamespace.mn')
success('TestForwardUsingNamespaceNested.mn')
success('TestFunction01.mn')
fail('TestFunction02.mn', 'incomplete type name')
success('TestGlobalInit.mn',
	'constValue: 7\n'
	'constFloat: 1.500000\n'
	'orderedB: 2\n'
	'runtimeValue: 563\n')
success('TestGlobalInitNamespace.mn',
	'5 8 22 1.500000 game\n'
	'6 1 33 50\n'
	'44 55 71 2 0\n'
	'order 1234567 count 2\n'
	'guard 77\n')
success('TestGlobalInitOnce.mn',
	'global: 1 2 0 3 9\n'
	'static: 4 5 0 6 1.500000\n'
	'allocate: 7 8\n'
	'count: 9\n'
	'write: 14 5\n')
fail('TestMissingFile.mn', 'unable to open')
fail('TestReturnMissingValue.mn', 'missing return value')
fail('TestReturnVoidValue.mn', 'meaningless return value specification')
success('TestNamespaceFqn.mn')
success('TestNamespaceScope.mn',
	'function: 1 2 36 4\n'
	'variable: 10 20 30 40\n'
	'using: 24 5 7\n'
	'static: 3 7\n'
	'array: 6 8\n'
	'struct: 9\n'
	'local: 8 7\n'
	'case: 3\n'
	'units guard 50\n'
	'units guard 50\n'
	'units guard 50\n'
	'locals: 1\n')
fail('TestNamespaceScopeAmbiguous.mn', "ambiguous symbol reference 'gValue': A::gValue, B::gValue")
fail('TestNamespaceScopeHidden.mn', "incomplete type name 'gValue'")
fail('TestMemberOfReturnValue.mn', 'cannot access a member or an element of a value that is not a variable')
success('TestPower.mn',
	'81 512 18\n'
	'1 -27 -2147483648\n'
	'0 1 -1\n'
	'2.250000 2.000000\n'
	'8 1.414214 5\n'
	'mana: actor Root halted: script error: division by zero\n')
fail('TestPriorityTypeAwait.mn', 'non-integer expression used as priority')
fail('TestPriorityTypeAwaitStart.mn', 'non-integer expression used as priority')
fail('TestPriorityTypeJoin.mn', 'non-integer expression used as priority')
fail('TestPriorityTypeRequest.mn', 'non-integer expression used as priority')
success('TestRefuse.mn',
	'fall\n'
	'refused\n'
	'guard\n')
success('TestRollback.mn',
	'== base\n'
	'low start\n'
	'mid start\n'
	'low end 10\n'
	'== zero\n'
	'low start\n'
	'mid start\n'
	'== current\n'
	'low start\n'
	'mid start\n'
	'mid end 20\n'
	'low end 10\n'
	'== member\n'
	'low start\n'
	'mid start\n'
	'low end 10\n'
	'== char\n'
	'low start\n'
	'mid start\n'
	'low end 10\n'
	'== assignment\n'
	'low start\n'
	'mid start\n'
	'low end 10\n'
	'== call\n'
	'low start\n'
	'mid start\n'
	'low end 10\n'
	'== function\n'
	'low start\n'
	'mid start\n'
	'low end 10\n'
	'== loop\n'
	'low start\n'
	'mid start\n'
	'low end 10\n'
	'== waiter\n'
	'mid start\n'
	'waiter resumed\n'
	'== end\n')
fail('TestRollbackType.mn', 'non-integer expression used as priority')
success('TestSizeof.mn',
	'basic: 1 2 1 4 4\n'
	'struct: 12 20 12\n'
	'pointer: 1\n'
	'constant: 12 3 20 2 24\n'
	'array: 7\n'
	'float: 6.000000\n'
	'case: ok\n'
	'locals: 1\n')
fail('TestSizeofVoid.mn', 'sizeof requires a type that has a size')
success('TestStatement.mn')
success('TestStatementDo.mn')
success('TestStatementFor.mn')
success('TestStatementGoto.mn',
	'forward: 1 2\n'
	'backward: 10\n'
	'loops: 8 125\n'
	'switch: 101 102 103\n'
	'same: 5\n'
	'same: 2\n'
	'end: 7\n'
	'lock: 3\n'
	'waits: 100\n'
	'locals: 1 2\n')
fail('TestStatementGotoDuplicate.mn', "label 'Again' already defined")
fail('TestStatementGotoLock.mn', "goto 'Out' cannot enter or leave a lock block")
fail('TestStatementGotoUndefined.mn', "label 'Missing' used but not defined")
success('TestStatementIf.mn')
success('TestStatementLock.mn',
	'continue: 0 2 3 count 4\n'
	'break: 3\n'
	'switch: default 0 two 2 default 3\n'
	'nested: 6\n'
	'locals: 1\n')
fail('TestStatementLockBreak.mn', 'illegal use of break statement')
success('TestStatementLoop.mn')
success('TestStatementSwitch.mn')
success('TestStatementSwitchFlow.mn',
	'one two other \n'
	'1 / 2 / d 1 / \n'
	'only 4 \n'
	'12 3 d 4 / 12 3 d 4 / 3 d 4 / 4 / d 4 / \n'
	'one none none \n'
	'return: 111 104 199\n'
	'float: 1.500000\n'
	'struct: 3 4\n'
	'nested: 11 12 19 20 0\n'
	'loops: 3100\n'
	'inside: 106 1\n'
	'evaluated: 1\n'
	'guide waited\n'
	'locals: 1 2\n')
success('TestStatementWhile.mn')
success('TestStringCompare.mn',
	'literal: 1 0 0 1\n'
	'not equal: 0 1\n'
	'global: 1 1\n'
	'function: 1 0\n'
	'member: 0 1\n'
	'unset: 0 0 1\n'
	'if: ok\n'
	'while: 3\n'
	'switch: Alice\n'
	'float: 2\n'
	'locals: 1 3\n')
fail('TestStringCompareMismatch.mn', 'incompatible type of operand')
fail('TestStringCompareOrder.mn', 'string comparisons are limited to == and !=')
fail('TestStringSwitchMismatch.mn', 'incompatible type of operand')
success('TestStruct01.mn')
success('TestStructImplicitThis.mn',
	'reset: 0\n'
	'set: 13 3 4\n'
	'total: 84 84\n'
	'parameter: 9 5\n'
	'local: 37 5\n'
	'global: 50 50\n'
	'instance: 5 111\n'
	'talk\n')
fail('TestStructImplicitThisCallVariable.mn', "unresolved method 'level' for type 'Counter'")
fail('TestStructImplicitThisConstant.mn', 'expression is not a constant expression')
fail('TestStructImplicitThisReadFunction.mn', "reference to undefined field 'level'")
fail('TestStructImplicitThisUnknown.mn', "incomplete type name 'missing'")
success('TestStructMethod01.mn')
success('TestStructNativeMethod.mn')
fail('TestStructMethodNonStruct.mn', 'member call on non-struct type')
success('TestStructMethodRequest.mn')
success('TestStructMethodInterrupt.mn',
	'interrupt: 208\n'
	'resumed: 107\n')
success('TestStructMethodReturn.mn',
	'local: 42\n'
	'nested: 48\n'
	'early return: 50\n'
	'struct result: 3\n'
	'recursive: 100\n'
	'actor variable: 15\n'
	'global variable: 25\n'
	'in function: 31\n')
fail('TestStructMethodUnknown.mn', "unresolved method 'Unknown' for type 'S'")
success('TestStructNamespace.mn')
fail('TestNativeFunctionBody.mn', 'syntax error')
success('TestStructCompare.mn',
	'pair: yes no no yes\n'
	'result: yes\n'
	'stack: 111\n'
	'vec3: yes no yes\n'
	'mixed: no yes no\n'
	'nested: yes no\n'
	'string: yes no\n'
	'switch: first second none\n'
	'switch vec3: up none\n'
	'loop: 1\n')
fail('TestStructCompareMismatch.mn', 'incompatible type of operand')
fail('TestStructCompareOrder.mn', 'struct comparisons are limited to == and !=')
fail('TestUsingAmbiguousActor.mn', 'ambiguous actor reference')
fail('TestUsingAmbiguousNamespaceSymbol.mn', 'ambiguous using')
fail('TestUsingAmbiguousType.mn', 'ambiguous type reference')
success('TestUsingNamespace.mn')
success('TestUsingResolveNamespacePath.mn')
success('TestUsingResolveSymbolImport.mn')
success('TestUsingScopeOrder.mn')
success('TestUsingSymbol.mn')
success('TestUnusedResult.mn', '11\n11\n107\n3\ncase\n')
success('TestVariable01.mn')
success('TestVariable02.mn')
success('TestVariableInitializer.mn',
	'global: 11 10 20 3.500000\n'
	'copy: 1 7 2\n'
	'vector: 1.500000 0.000000 3.500000\n'
	'nested: 2 2.500000\n'
	'function: 104\n'
	'basic: 2 3.000000 1 text\n'
	'actor: self\n')
fail('TestVariableInitializerMember.mn', 'can initialize variable in local space only')
fail('TestVariableInitializerMismatch.mn', 'incompatible type of operand')
fail('TestVariableInitializerUnknown.mn', "incomplete type name 'UnknownType'")
success('TestAddressArithmetic.mn',
	'field 11 22 33\n'
	'array 100 200 400\n'
	'copy 11 22 33\n')
# 実行時エラーはアクターを停止させるだけで、プロセスの終了コードは0のままです
success('TestRuntimeDivideByZero.mn',
	'before 10\n'
	'mana: actor TestDivideByZeroRoot halted: script error: division by zero\n')
success('TestRuntimeSubscriptRange.mn',
	'before 1\n'
	'mana: actor TestSubscriptRangeRoot halted: script error: '
	'subscript out of range: index 100 is outside the array of 4 element(s)\n')

################################################################################
# 追加したスクリプトの登録漏れで、テストが黙って実行されない事を防ぎます
unlisted = sorted(set(glob.glob('*.mn')) - Tested)
for name in unlisted:
	print(f"unlisted test: {name} is not run by test.py ... Failed")
	Result += 1

print(f"{Result} failure(s)")
exit(Result)
