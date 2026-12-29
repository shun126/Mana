%{
/*!
 * mana (compiler)
 *
 * @author	Shun Moriya
 * @date	2016-
 */
%}

%require "3.8"
%language "c++"

%define api.parser.class {Parser}
%define api.namespace {mana}
%define api.value.type variant
%define parse.error detailed

%parse-param { mana::ParsingDriver* mParsingDriver }

%code requires
{
	#include "../runner/common/Setup.h"
	#include "SyntaxNode.h"
	#include "TypeDescriptor.h"

	namespace mana {
		class ParsingDriver;

		struct ActionReference
		{
			std::shared_ptr<mana::SyntaxNode> actor;
			std::string_view action;
			bool legacy = false;
		};
	}
}

%code top
{
	#include "../runner/common/Setup.h"
	#include "ErrorHandler.h"
	#include "Lexer.h"
	#include "ParsingDriver.h"
	#include "Symbol.h"
	#include "SyntaxNode.h"
	#include "TypeDescriptor.h"

#include "CodeGenerator.h"
#include "GlobalAddressResolver.h"
#include "GlobalSemanticAnalyzer.h"
#include "DataBuffer.h"
#include "SyntaxNode.h"
#include "TypeDescriptorFactory.h"

	#include "ParserDeclaration.inl"
	#include <memory>
	#include <string_view>
}

%type	<std::shared_ptr<mana::SyntaxNode>> block case cases left_hand constant expression statement statements variable_size variable_sizes variable_type function struct_member struct_members struct action actions actor declarator declaration allocate_declarations declarations primary arg_calls arg_decls variable_decl const_decl line
%type	<std::string_view> qualified_name
%type	<mana::ActionReference> action_ref

/*
 * NOTE: Keep tokens in sync with Lexer.l.
 * Each alias string must match the keyword or operator that Lexer.l returns the token for,
 * and every token except the precedence-only ones (tUPLUS, tUMINUS, tUINC, tUDEC) must be returned by Lexer.l.
 * The compiler cannot detect a mismatched alias or an unused token.
 */
%token	<mana::int_t> tDIGIT "integer literal"
%token	<mana::float_t> tREAL "real literal"
%token	<std::string_view> tSTRING "string literal"
%token	<std::string_view> tIDENTIFIER "identifier"
%token	<std::shared_ptr<mana::TypeDescriptor>> tTYPE "type name"

%token	tDEFINE "define"
%token	tUNDEF "undef"
%token	tINCLUDE "include"
%token	tIMPORT "import"
%token	tCONST "const"
%token	tNATIVE "native"
%token	tSTRUCT "struct"
%token	tACTOR "actor"
%token	tPHANTOM "phantom"
%token	tACTION "action"
%token	tMODULE "module"
%token	tEXTEND "extend"
%token	tNAMESPACE "namespace"
%token	tUSING "using"
%token	tFALSE "false"
%token	tTRUE "true"
%token	tPRIORITY "priority"
%token	tSELF "self"
%token	tSENDER "sender"
%token	tTHIS "this"
%token	tNIL "Nil"
%token	tREQUEST "request"
%token	tAwaitStart "awaitStart"
%token	tAwait "await"
%token	tJOIN "join"
%token	tBREAK "break"
%token	tCONTINUE "continue"
%token	tCASE "case"
%token	tDEFAULT "default"
%token	GOTO "goto"
%token	tHALT "halt"
%token	tLOCK "lock"
%token	tDC "::"
%token	tARROW "->"
%token	tDO "do"
%token	tELSE "else"
%token	tFOR "for"
%token	tIF "if"
%token	tLOOP "loop"
%token	tYIELD "yield"
%token	tRETURN "return"
%token	tROLLBACK "rollback"
%token	tSWITCH "switch"
%token	tWHILE "while"
%token	tPRINT "print"
%token	tSTATIC "static"
%token	tALLOCATE "allocate"
%token	tCOMPLY "comply"
%token	tREFUSE "refuse"

%token	tAMUL "*="
%token	tADIV "/="
%token	tAMOD "%="
%token	tAADD "+="
%token	tASUB "-="
%token	tALSHFT "<<="
%token	tARSHFT ">>="
%token	tAAND "&="
%token	tAOR "|="
%token	tAXOR "^="
%token	tAND "&&"
%token	tOR "||"
%token	tEQ "=="
%token	tNE "!="
%token	tGE ">="
%token	tLE "<="
%token	tLSHFT "<<"
%token	tRSHFT ">>"
%token	tPOW "**"
%token	tSIZEOF "sizeof"
%token	tINC "++"
%token	tDEC "--"

%right		'=' tAADD tASUB tAMUL tADIV tAMOD tAAND tAOR tAXOR tALSHFT tARSHFT
%right		'?' ':'
%left		tAND tOR
%nonassoc	tEQ tNE
%nonassoc	'>' tGE tLE '<'
%left		'|' '^'
%left		'&'
%left		tLSHFT tRSHFT
%left		'+' '-'
%left		'*' '/' '%'
%right		tPOW
%right		tSIZEOF
%right		'!' '~'
%right		tUPLUS tUMINUS
%left		tINC tDEC
%right		tUINC tUDEC

%%
program			: line
					{
						auto root = mParsingDriver->InjectGlobalInitializers($1);
						mParsingDriver->SetRootSyntaxNode(root);

						auto globalSemanticAnalyzer = mParsingDriver->GetGlobalSemanticAnalyzer();
						globalSemanticAnalyzer->Resolve(root);

						auto codeGenerator = mParsingDriver->GetCodeGenerator();
						codeGenerator->GenerateCode(root, true);

						auto globalAddressResolver = mParsingDriver->GetCodeGenerator()->GetGlobalAddressResolver();
						globalAddressResolver->ResolveAddress();
					}
				;
				
line			: // empty
					{ $$ = nullptr; }
				| declarations line
					{ $$ = mParsingDriver->Bind($1, $2); }
				;

declarations	: actor
				| struct
				| function
				| declaration ';'
				| tNAMESPACE qualified_name '{' line '}'
					{ $$ = mParsingDriver->CreateNamespace($2, $4); }
				| tUSING qualified_name ';'
					{ $$ = mParsingDriver->CreateUsing($2); }

				| tNATIVE variable_type tIDENTIFIER '(' arg_decls ')' ';'
					{ $$ = mParsingDriver->CreateNativeFunction($2, $3, $5); }

				| tALLOCATE tDIGIT '{' allocate_declarations '}' 
					{ $$ = mParsingDriver->CreateDeclareMemory($2, $4); }
				| tSTATIC '{' allocate_declarations '}'
					{ $$ = mParsingDriver->CreateDeclareStaticMemory(0, $3); }
				| tSTATIC tALLOCATE tDIGIT '{' allocate_declarations '}'
					{ $$ = mParsingDriver->CreateDeclareStaticMemory($3, $5); }

				| tINCLUDE tSTRING ';'
					{ $$ = nullptr; if(! lexer::Open($2, false)){ YYABORT; } }
				| tIMPORT tSTRING ';'
					{ $$ = nullptr; if(! lexer::Open($2, true)){ YYABORT; } }
				;

allocate_declarations
				: // empty
					{ $$ = nullptr; }
				| variable_decl ';' allocate_declarations
					{ $$ = mParsingDriver->Bind($1, $3); }
				;

declaration		: variable_decl
				| const_decl
				;

actor			: tACTOR tIDENTIFIER '{' actions '}'
					{ $$ = mParsingDriver->CreateActor($2, $4); }
				| tPHANTOM tIDENTIFIER '{' actions '}'
					{ $$ = mParsingDriver->CreatePhantom($2, $4); }
				| tMODULE tIDENTIFIER '{' actions '}'
					{ $$ = mParsingDriver->CreateModule($2, $4); }
				;

actions			: // empty
					{ $$ = nullptr; }
				| action actions
					{ $$ = mParsingDriver->Bind($1, $2); }
				;

action			: tACTION tIDENTIFIER optional_empty_parens block
					{ $$ = mParsingDriver->CreateAction($2, $4); }
				| tEXTEND qualified_name ';'
					{ $$ = mParsingDriver->CreateExtend($2); }
				| declaration ';'
				;

struct			: tSTRUCT tIDENTIFIER '{' struct_members '}'
					{ $$ = mParsingDriver->CreateStruct($2, $4); }
				;

struct_members	: // empty
					{ $$ = nullptr; }
				| struct_member struct_members
					{ $$ = mParsingDriver->Bind($1, $2); }
				;

struct_member	: variable_decl ';'
				| function
				| tNATIVE variable_type tIDENTIFIER '(' arg_decls ')' ';'
					{ $$ = mParsingDriver->CreateNativeFunction($2, $3, $5); }
				;

function		: variable_type tIDENTIFIER '(' arg_decls ')' block
					{ $$ = mParsingDriver->CreateInternalFunction($1, $2, $4, $6); }
				| variable_type tIDENTIFIER block
					{ $$ = mParsingDriver->CreateInternalFunction($1, $2, nullptr, $3); }
				;

variable_type	: qualified_name
					{ $$ = mParsingDriver->CreateTypeDescription($1); }
				| tTYPE
					{ $$ = mParsingDriver->CreateTypeDescription($1); }
				;

block			: '{' statements '}'
					{ $$ = mParsingDriver->CreateBlock($2); }
				;

statements		: // empty
					{ $$ = nullptr; }
				| statement statements
					{ $$ = mParsingDriver->Bind($1, $2); }
				;
statement		: tIF '(' expression ')' statement
					{ $$ = mParsingDriver->CreateIf($3, $5, nullptr); }
				| tIF '(' expression ')' statement tELSE statement
					{ $$ = mParsingDriver->CreateIf($3, $5, $7); }
				| tSWITCH '(' expression ')' '{' cases '}'
					{ $$ = mParsingDriver->CreateSwitch($3, $6); }
				| tWHILE '(' expression ')' statement
					{ $$ = mParsingDriver->CreateWhile($3, $5); }
				| tDO statement tWHILE '(' expression ')' ';'
					{ $$ = mParsingDriver->CreateDoWhile($2, $5); }
				| tFOR '(' expression ';' expression ';' expression ')' statement
					{ $$ = mParsingDriver->CreateFor(mParsingDriver->CreateExpressionStatement($3), $5, $7, $9); }
				| tFOR '(' variable_decl ';' expression ';' expression ')' statement
					{ $$ = mParsingDriver->CreateFor($3, $5, $7, $9); }
				| tLOOP statement
					{ $$ = mParsingDriver->CreateLoop($2); }
				| tLOCK statement
					{ $$ = mParsingDriver->CreateLock($2); }
				| GOTO tIDENTIFIER ';'
					{ $$ = mParsingDriver->CreateGoto($2); }
				| tIDENTIFIER ':'
					{ $$ = mParsingDriver->CreateLabel($1); }
				| tRETURN ';'
					{ $$ = mParsingDriver->CreateReturn(nullptr); }
				| tRETURN expression ';'
					{ $$ = mParsingDriver->CreateReturn($2); }
				| tROLLBACK expression ';'
					{ $$ = mParsingDriver->CreateRollback($2); }
				| tBREAK ';'
					{ $$ = mParsingDriver->CreateBreak(); }
				| tCONTINUE ';'
					{ $$ = mParsingDriver->CreateContinue(); }
				| tHALT '(' ')' ';'
					{ $$ = mParsingDriver->CreateHalt(); }
				| tYIELD '(' ')' ';'
					{ $$ = mParsingDriver->CreateYield(); }
				| tCOMPLY '(' ')' ';'
					{ $$ = mParsingDriver->CreateComply(); }
				| tREFUSE '(' ')' ';'
					{ $$ = mParsingDriver->CreateRefuse(); }
				| tPRINT '(' arg_calls ')' ';'
					{ $$ = mParsingDriver->CreatePrint($3); }
				| tREQUEST '(' expression ',' action_ref ')' ';'
					{ $$ = mParsingDriver->CreateRequest($3, $5.actor, $5.action); }
				| tAwaitStart '(' expression ',' action_ref ')' ';'
					{ $$ = mParsingDriver->CreateAwaitStart($3, $5.actor, $5.action); }
				| tAwait '(' expression ',' action_ref ')' ';'
					{ $$ = mParsingDriver->CreateAwait($3, $5.actor, $5.action); }
				| tJOIN '(' expression ','  expression ')' ';'
					{ $$ = mParsingDriver->CreateJoin($3, $5); }
				| block
				| declaration ';'
				| expression ';'
					{ $$ = mParsingDriver->CreateExpressionStatement($1); }
				| ';'
					{ $$ = nullptr; }
				| error ';'
					{ $$ = nullptr; yyerrok; yyclearin; }
				| error '}'
					{ $$ = nullptr; yyerrok; yyclearin; }
				;

expression		: left_hand '=' expression
					{ $$ = mParsingDriver->CreateAssignValue($1, $3); }
				| expression tAND expression
					{ $$ = mParsingDriver->CreateLogicalAnd($1, $3); }
				| expression tOR expression
					{ $$ = mParsingDriver->CreateLogicalOr($1, $3); }
				| expression tAADD expression
					{ $$ = mParsingDriver->CreateAddAndAssign($1, $3); }
				| expression tASUB expression
					{ $$ = mParsingDriver->CreateSubAndAssign($1, $3); }
				| expression tAMUL expression
					{ $$ = mParsingDriver->CreateMulAndAssign($1, $3); }
				| expression tADIV expression
					{ $$ = mParsingDriver->CreateDivAndAssign($1, $3); }
				| expression tAMOD expression
					{ $$ = mParsingDriver->CreateModAndAssign($1, $3); }
				| expression tAAND expression
					{ $$ = mParsingDriver->CreateAndAndAssign($1, $3); }
				| expression tAOR expression
					{ $$ = mParsingDriver->CreateOrAndAssign($1, $3); }
				| expression tAXOR expression
					{ $$ = mParsingDriver->CreateXorAndAssign($1, $3); }
				| expression tALSHFT expression
					{ $$ = mParsingDriver->CreateLeftShiftAndAssign($1, $3); }
				| expression tARSHFT expression
					{ $$ = mParsingDriver->CreateRightShiftAndAssign($1, $3); }
				| expression '+' expression
					{ $$ = mParsingDriver->CreateAdd($1, $3); }
				| expression '-' expression
					{ $$ = mParsingDriver->CreateSub($1, $3); }
				| expression '*' expression
					{ $$ = mParsingDriver->CreateMul($1, $3); }
				| expression '/' expression
					{ $$ = mParsingDriver->CreateDiv($1, $3); }
				| expression '%' expression
					{ $$ = mParsingDriver->CreateMod($1, $3); }
				| expression tPOW expression
					{ $$ = mParsingDriver->CreatePow($1, $3); }
				| expression '&' expression
					{ $$ = mParsingDriver->CreateAnd($1, $3); }
				| expression '|' expression
					{ $$ = mParsingDriver->CreateOr($1, $3); }
				| expression '^' expression
					{ $$ = mParsingDriver->CreateXor($1, $3); }
				| expression tLSHFT expression
					{ $$ = mParsingDriver->CreateLeftShift($1, $3); }
				| expression tRSHFT expression
					{ $$ = mParsingDriver->CreateRightShift($1, $3); }
				| expression '>' expression
					{ $$ = mParsingDriver->CreateGreater($1, $3); }
				| expression tGE expression
					{ $$ = mParsingDriver->CreateGreaterEqual($1, $3); }
				| expression '<' expression
					{ $$ = mParsingDriver->CreateLess($1, $3); }
				| expression tLE expression
					{ $$ = mParsingDriver->CreateLessEqual($1, $3); }
				| expression tEQ expression
					{ $$ = mParsingDriver->CreateEqual($1, $3); }
				| expression tNE expression
					{ $$ = mParsingDriver->CreateNotEqual($1, $3); }
				| tINC expression
					{ $$ = mParsingDriver->CreateIncrement($2); }
				| tDEC expression
					{ $$ = mParsingDriver->CreateDecrement($2); }
				| expression tINC %prec tUINC
					{ $$ = mParsingDriver->CreatePostfixIncrement($1); }
				| expression tDEC %prec tUDEC
					{ $$ = mParsingDriver->CreatePostfixDecrement($1); }
				| expression '?' expression ':' expression
					{ $$ = mParsingDriver->CreateExpressionIf($1, $3, $5); }
				| primary
				;

primary			: '-' expression %prec tUMINUS
					{ $$ = mParsingDriver->CreateNegative($2); }
				| '+' expression %prec tUPLUS
					{ $$ = $2; }
				| '!' expression
					{ $$ = mParsingDriver->CreateNot($2); }
				| '~' expression
					{ $$ = mParsingDriver->CreateComplement1($2); }
				| tSIZEOF '(' variable_type ')'
					{ $$ = mParsingDriver->CreateSizeOf($3); }
				| qualified_name '(' arg_calls ')'
					{ $$ = mParsingDriver->CreateCall($1, $3); }
				| constant
				| left_hand
				;

constant		: tFALSE
					{ $$ = mParsingDriver->CreateBool(false); }
				| tTRUE
					{ $$ = mParsingDriver->CreateBool(true); }
				| tPRIORITY
					{ $$ = mParsingDriver->CreatePriority(); }
				| tSELF
					{ $$ = mParsingDriver->CreateSelf(); }
				| tSENDER
					{ $$ = mParsingDriver->CreateSender(); }
				| tNIL
					{ $$ = mParsingDriver->CreateNil(); }
				| tDIGIT
					{ $$ = mParsingDriver->CreateInteger($1); }
				| tREAL
					{ $$ = mParsingDriver->CreateFloat($1); }
				| tSTRING
					{ $$ = mParsingDriver->CreateString($1); }
				;

left_hand		: left_hand '.' tIDENTIFIER
					{ $$ = mParsingDriver->CreateMemberVariable($1, $3); }
				| left_hand '.' tIDENTIFIER '(' arg_calls ')'
					{ $$ = mParsingDriver->CreateMemberFunction($1, $3, $5); }
				| left_hand '[' expression ']'
					{ $$ = mParsingDriver->CreateArray($1, $3); }
				| qualified_name
					{ $$ = mParsingDriver->CreateIdentifier($1); }
				| tTHIS
					{ $$ = mParsingDriver->CreateThis(); }
				| '(' expression ')'
					{ $$ = $2; }
				;

qualified_name	: tIDENTIFIER
					{ $$ = $1; }
				| qualified_name tDC tIDENTIFIER
					{ $$ = mParsingDriver->CreateQualifiedName($1, $3); }
				;

action_ref		: expression tARROW tIDENTIFIER optional_empty_parens
					{
						$$.actor = $1;
						$$.action = $3;
					}
				| expression
					{
						// Actor::action と Actor::action() は、名前空間で修飾した変数や関数と同じ形をしています
						const std::string_view name = mParsingDriver->GetLegacyActionReferenceName($1);
						if (name.empty())
						{
							mana::CompileError("action reference must be written as 'actor->action'");
							YYABORT;
						}

						const size_t delimiter = name.rfind("::");
						const std::string_view actorName = name.substr(0, delimiter);
						if (actorName.find("::") != std::string_view::npos)
						{
							mana::CompileError({ "legacy action reference cannot use namespace '", actorName, "'" });
						}
						else
						{
							mana::CompileWarning({ "legacy action reference '", name, "' is deprecated. Use '->' instead." });
						}
						$$.actor = mParsingDriver->CreateIdentifier(actorName);
						$$.action = name.substr(delimiter + 2);
						$$.legacy = true;
					}
				;

optional_empty_parens
				: // empty
				| '(' ')'
				;

cases			: case
				| case cases
					{ $$ = mParsingDriver->Bind($1, $2); }
				;
case			: tCASE expression ':' statements
					{ $$ = mParsingDriver->CreateSwitchCaseNode($2, $4); }
				| tDEFAULT ':' statements
					{ $$ = mParsingDriver->CreateSwitchDefaultNode($3); }
				;

arg_calls		: /* empty */
					{ $$ = nullptr; }
				| expression
					{ $$ = mParsingDriver->CreateArgumentNode($1); }
				| expression ',' arg_calls
					{ $$ = mParsingDriver->CreateArgumentNode($1, $3); }
				;

arg_decls		: // empty
					{ $$ = nullptr; }
				| variable_decl
					{ $$ = mParsingDriver->CreateDeclareArgumentNode($1); }
				| arg_decls ',' variable_decl
					{ $$ = mParsingDriver->CreateDeclareArgumentNode($1, $3); }
				;


variable_decl	: variable_type declarator
					{ $$ = mParsingDriver->CreateDeclareVariableNode($1, $2, nullptr); }
				| variable_type declarator '=' expression
					{ $$ = mParsingDriver->CreateDeclareVariableNode($1, $2, $4); }
				;
				;

const_decl		: tCONST variable_type tIDENTIFIER '=' expression
					{ $$ = mParsingDriver->CreateConstDeclarationNode($2, $3, $5); }
				;

declarator		: tIDENTIFIER
					{ $$ = mParsingDriver->CreateDeclaratorNode($1); }
				| tIDENTIFIER variable_sizes
					{ $$ = mParsingDriver->CreateDeclaratorNode($1, $2); }
				;

variable_sizes	: variable_size
				| variable_size variable_sizes
					{ $1->SetLeftNode($2); $$ = $1; }
				;
variable_size	: '[' tDIGIT ']'
					{ $$ = 	mParsingDriver->CreateVariableSizeNode($2); }
				| '[' qualified_name ']'
					{ $$ = 	mParsingDriver->CreateVariableSizeNode($2); }
				;
%%

#include "ParserDefinition.inl"
