#include "decompiler.h"
#include "decompilationUtils.h"
#include "functions.h"
#include "operations.h"
#include "assignment.h"
#include "returnStatements.h"
#include "functionCalls.h"
#include "intrinsics.h"
#include "conditions.h"
#include "dataTypes.h"
#include "localRegVars.h"
#include "stringRefs.h"

enum JdcStatus decompileFunction(struct DecompilationParameters* params, struct JdcStr* result, struct JdcStr* statusMessage, int32_t* errorInstructionIndex)
{
	params->currentFunc->numOfLines = 0;
	params->numOfIndents = 0;

	if (!params->currentFunc->hasDoneInitialAnalysis)
	{
		if (ERROR_JDC == getAllLocalRegVars(params))
		{
			strcpyJdc(statusMessage, "Error getting all local reg vars.");
			return ERROR_JDC;
		}

		if (ERROR_JDC == getAllReturnedVars(params))
		{
			strcpyJdc(statusMessage, "Error getting all returned vars.");
			return ERROR_JDC;
		}

		if (ERROR_JDC == getAllStringRefs(params))
		{
			strcpyJdc(statusMessage, "Error getting all string refs.");
			return ERROR_JDC;
		}

		params->currentFunc->associatedInstructionsBufferLen = params->currentFunc->lastInstructionIndex - params->currentFunc->firstInstructionIndex;
		params->currentFunc->associatedInstructions = (struct AssociatedInstructions*)calloc(params->currentFunc->associatedInstructionsBufferLen, sizeof(struct AssociatedInstructions));
		if (!params->currentFunc->associatedInstructions)
		{
			return ERROR_JDC;
		}

		params->currentFunc->hasDoneInitialAnalysis = 1;
	}

	for (int32_t i = 0; i < params->currentFunc->numOfStringRefs; i++)
	{
		struct StringRef* stringRef = &params->currentFunc->stringRefs[i];
		addDecompiledLine(params, result, -1, "const char %s[%d] = \"%s\"; // string at 0x%llX", stringRef->bufferName.buffer, stringRef->strLen + 1, stringRef->str.buffer, stringRef->stringAddress);

		if (i == params->currentFunc->numOfStringRefs - 1)
		{
			addDecompiledLine(params, result, -1, "");
		}
	}

	struct JdcStr functionHeader = initializeJdcStr();
	if (ERROR_JDC == generateFunctionHeader(params->currentFunc, params->useStdInt, &functionHeader))
	{
		strcpyJdc(statusMessage, "Error generating function header.");
		if (errorInstructionIndex) { *errorInstructionIndex = params->currentFunc->firstInstructionIndex; }
		return ERROR_JDC;
	}

	addDecompiledLine(params, result, params->currentFunc->firstInstructionIndex, functionHeader.buffer);
	freeJdcStr(&functionHeader);

	addDecompiledLine(params, result, params->currentFunc->firstInstructionIndex, "{");

	params->numOfIndents = 1;

	if (ERROR_JDC == declareAllLocalVariables(params, result))
	{
		strcpyJdc(statusMessage, "Error declaring local variables.");
		if (errorInstructionIndex) { *errorInstructionIndex = params->currentFunc->firstInstructionIndex; }
		return ERROR_JDC;
	}

	bool isInUnreachableState = false;
	int32_t numOfSkippedInstructions = 0;
	for (int32_t i = params->currentFunc->firstInstructionIndex; i <= params->currentFunc->lastInstructionIndex; i++)
	{
		struct DisassembledInstruction* currentInstruction = &(params->instructions[i]);

		if (params->numOfIndents < 1)
		{
			sprintfJdc(statusMessage, false, "Bad indentation. There is an error with condition handling at 0x%llX.", currentInstruction->address);
			if (errorInstructionIndex) { *errorInstructionIndex = i; }
			return ERROR_JDC;
		}

		if (ERROR_JDC == isOpcodeImplementedInDecompiler(currentInstruction->opcode)) // temporary check
		{
			sprintfJdc(statusMessage, false, "%s at 0x%llX is not yet handled in the decompiler.", opcodeMnemonicStrs[currentInstruction->opcode], currentInstruction->address);
			if (errorInstructionIndex) { *errorInstructionIndex = i; }
			return ERROR_JDC;
		}

		if (isInUnreachableState)
		{
			struct Condition* cond = getConditionFromDstInstruction(params, i);
			if (cond)
			{
				if (numOfSkippedInstructions > 0)
				{
					for (int32_t j = numOfSkippedInstructions; j > 0; j--)
					{
						addAssociatedInstruction(params->currentFunc, i - j);
					}

					addDecompiledLine(params, result, -1, "// %i instruction(s) skipped", numOfSkippedInstructions);
				}

				isInUnreachableState = false;
				numOfSkippedInstructions = 0;

				if (cond && cond->conditionType != DO_WHILE_CT)
				{
					i--; // decompileConditionEnds checks for the last body index, not the jmp dst
					if (ERROR_JDC == decompileConditionEnds(params, i, &isInUnreachableState, result))
					{
						sprintfJdc(statusMessage, false, "Error decompiling end of condition at 0x%llX.", currentInstruction->address);
						if (errorInstructionIndex) { *errorInstructionIndex = i; }
						return ERROR_JDC;
					}

					continue;
				}
			}
			else
			{
				numOfSkippedInstructions++;
				continue;
			}
		}

		if (ERROR_JDC == decompileConditionStarts(params, i, &isInUnreachableState, result))
		{
			sprintfJdc(statusMessage, false, "Error decompiling start of condition at 0x%llX.", currentInstruction->address);
			if (errorInstructionIndex) { *errorInstructionIndex = i; }
			return ERROR_JDC;
		}

		struct Function* callee;
		struct Intrinsic* intrinsic;
		if (checkForKnownFunctionCall(params, i, &callee))
		{
			if (ERROR_JDC == decompileKnownFunctionCall(params, i, callee, result))
			{
				sprintfJdc(statusMessage, false, "Error decompiling known function call at 0x%llX.", currentInstruction->address);
				if (errorInstructionIndex) { *errorInstructionIndex = i; }
				return ERROR_JDC;
			}
		}
		else if (checkForUnknownFunctionCall(params, i))
		{
			if (ERROR_JDC == decompileUnknownFunctionCall(params, i, result))
			{
				sprintfJdc(statusMessage, false, "Error decompiling unknown function call at 0x%llX.", currentInstruction->address);
				if (errorInstructionIndex) { *errorInstructionIndex = i; }
				return ERROR_JDC;
			}
		}
		else if (checkForVoidIntrinsic(params, i, &intrinsic))
		{
			if (ERROR_JDC == decompileVoidIntrinsic(params, i, intrinsic, result))
			{
				sprintfJdc(statusMessage, false, "Error decompiling intrinsic function at 0x%llX.", currentInstruction->address);
				if (errorInstructionIndex) { *errorInstructionIndex = i; }
				return ERROR_JDC;
			}
		}
		else if (checkForAnyAssignments(params, i))
		{
			if (ERROR_JDC == decompileOperation(params, i, NO_REG, 1, 0, result, 0))
			{
				sprintfJdc(statusMessage, false, "Error decompiling assignment at 0x%llX.", currentInstruction->address);
				if (errorInstructionIndex) { *errorInstructionIndex = i; }
				return ERROR_JDC;
			}
		}

		if (checkForReturnStatement(params, i))
		{
			if (ERROR_JDC == decompileReturnStatement(params, i, &isInUnreachableState, result))
			{
				sprintfJdc(statusMessage, false, "Error decompiling return statement at 0x%llX.", currentInstruction->address);
				if (errorInstructionIndex) { *errorInstructionIndex = i; }
				return ERROR_JDC;
			}
		}

		if (ERROR_JDC == decompileConditionEnds(params, i, &isInUnreachableState, result))
		{
			sprintfJdc(statusMessage, false, "Error decompiling end of condition at 0x%llX.", currentInstruction->address);
			if (errorInstructionIndex) { *errorInstructionIndex = i; }
			return ERROR_JDC;
		}
	}

	if (params->numOfIndents != 1)
	{
		strcpyJdc(statusMessage, "Bad indentation. There is an error with condition handling and the decompilation did not finish at one indentation.");
		if (errorInstructionIndex) { *errorInstructionIndex = params->currentFunc->lastInstructionIndex; }
		return ERROR_JDC;
	}

	addAssociatedInstruction(params->currentFunc, params->currentFunc->lastInstructionIndex);
	params->currentFunc->numOfLines++;
	return strcatJdc(result, "}");
}

static enum JdcStatus getAllReturnedVars(struct DecompilationParameters* params)
{
	for (int32_t i = params->currentFunc->firstInstructionIndex; i <= params->currentFunc->lastInstructionIndex; i++)
	{
		struct Function* callee = 0;
		if ((checkForKnownFunctionCall(params, i, &callee) && callee && callee->returnType.primitiveType != VOID_TYPE) || checkForUnknownFunctionCall(params, i))
		{
			enum Register returnReg = callee ? callee->returnReg : AX_X86_REG;
			if (isRegisterAccessedBeforeInit(params, i + 1, params->currentFunc->lastInstructionIndex, returnReg, 0, 0) ||
				(checkForReturnStatement(params, i) && compareRegisters(params->currentFunc->returnReg, returnReg))) // this is if it is an unknown call that also returns
			{
				uint64_t calleeAddress = resolveJmpChain(params, i);
				struct DisassembledInstruction* callInstruction = &(params->instructions[i]);

				if (callee)
				{
					if (ERROR_JDC == addReturnedVar(params->currentFunc, callee->returnType, calleeAddress, callInstruction->address, returnReg, callee->name.buffer))
					{
						return ERROR_JDC;
					}
				}
				else
				{
					struct DataType guessedReturnType = { 0 };
					guessedReturnType.primitiveType = getAddressPrimitive(params->isa);

					int32_t importIndex = getImportIndexByAddress(params, calleeAddress);
					if (importIndex != -1)
					{
						if (ERROR_JDC == addReturnedVar(params->currentFunc, guessedReturnType, calleeAddress, callInstruction->address, returnReg, params->imports[importIndex].name.buffer))
						{
							return ERROR_JDC;
						}
					}
					else
					{
						if (ERROR_JDC == addReturnedVar(params->currentFunc, guessedReturnType, calleeAddress, callInstruction->address, returnReg, "funcPtr"))
						{
							return ERROR_JDC;
						}
					}
				}
			}
		}
	}

	return SUCCESS_JDC;
}

enum JdcStatus generateFunctionHeader(struct Function* function, bool useStdInt, struct JdcStr* result)
{
	struct JdcStr typeStr = initializeJdcStr();

	dataTypeToStr(function->returnType, useStdInt, &typeStr);
	sprintfJdc(result, false, "%s %s %s(", typeStr.buffer, callingConventionStrs[function->callingConvention], function->name.buffer);

	for (int32_t i = 0; i < function->numOfRegVars; i++)
	{
		if (function->regVars[i].isArgument)
		{
			dataTypeToStr(function->regVars[i].dataType, useStdInt, &typeStr);
			sprintfJdc(result, true, "%s %s, ", typeStr.buffer, function->regVars[i].name.buffer);
		}
	}

	for (int32_t i = 0; i < function->numOfStackVars; i++)
	{
		if (function->stackVars[i].isArgument)
		{
			dataTypeToStr(function->stackVars[i].dataType, useStdInt, &typeStr);
			sprintfJdc(result, true, "%s %s, ", typeStr.buffer, function->stackVars[i].name.buffer);
		}
	}

	size_t len = strlen(result->buffer);
	if (result->buffer[len - 1] != '(')
	{
		result->buffer[len - 2] = ')';
		result->buffer[len - 1] = 0;
	}
	else
	{
		strcatJdc(result, ")");
	}

	freeJdcStr(&typeStr);
	return SUCCESS_JDC;
}

static enum JdcStatus declareAllLocalVariables(struct DecompilationParameters* params, struct JdcStr* result)
{
	struct JdcStr typeStr = initializeJdcStr();
	bool declaredAVar = false;

	for (int32_t i = 0; i < params->currentFunc->numOfStackVars; i++)
	{
		struct StackVariable* stackVar = &params->currentFunc->stackVars[i];
		if (!stackVar->isArgument)
		{
			dataTypeToStr(stackVar->dataType, params->useStdInt, &typeStr);

			struct JdcStr varNameTmp = copyJdcStr(&stackVar->name);
			if (stackVar->dataType.arrayLen > 1)
			{
				sprintfJdc(&varNameTmp, true, "[%u]", stackVar->dataType.arrayLen);
			}
			strcatJdc(&varNameTmp, ";");

			addDecompiledLine(params, result, params->currentFunc->firstInstructionIndex, "%s %s", typeStr.buffer, varNameTmp.buffer);
			freeJdcStr(&varNameTmp);
			declaredAVar = true;
		}
	}

	for (int32_t i = 0; i < params->currentFunc->numOfRegVars; i++)
	{
		struct RegisterVariable* localRegVar = &params->currentFunc->regVars[i];
		if (!localRegVar->isArgument)
		{
			dataTypeToStr(localRegVar->dataType, params->useStdInt, &typeStr);

			struct RegisterVariable* regArg = getRegArgByReg(params->currentFunc, localRegVar->reg);
			if (regArg && checkRegVarScope(params, localRegVar, params->currentFunc->firstInstructionIndex, true))
			{
				if (doDataTypesRequireCasting(localRegVar->dataType, regArg->dataType, params->isa))
				{
					addDecompiledLine(params, result, params->currentFunc->firstInstructionIndex, "%s %s = (%s)%s;", typeStr.buffer, localRegVar->name.buffer, typeStr.buffer, regArg->name.buffer);
				}
				else
				{
					addDecompiledLine(params, result, params->currentFunc->firstInstructionIndex, "%s %s = %s;", typeStr.buffer, localRegVar->name.buffer, regArg->name.buffer);
				}
			}
			else
			{
				addDecompiledLine(params, result, params->currentFunc->firstInstructionIndex, "%s %s;", typeStr.buffer, localRegVar->name.buffer);
			}

			declaredAVar = true;
		}
	}

	for (int32_t i = 0; i < params->currentFunc->numOfReturnedVars; i++)
	{
		bool isReturnRegVar = false;
		for (int32_t j = 0; j < params->currentFunc->numOfRegVars; j++)
		{
			if (!params->currentFunc->regVars[j].isArgument && compareRegisters(params->currentFunc->regVars[j].reg, params->currentFunc->returnedVars[i].returnReg))
			{
				isReturnRegVar = true;
				break;
			}
		}

		if (!isReturnRegVar)
		{
			dataTypeToStr(params->currentFunc->returnedVars[i].dataType, params->useStdInt, &typeStr);
			addDecompiledLine(params, result, params->currentFunc->firstInstructionIndex, "%s %s;", typeStr.buffer, params->currentFunc->returnedVars[i].name.buffer);
			declaredAVar = true;
		}
	}

	if (declaredAVar)
	{
		addDecompiledLine(params, result, -1, "");
	}

	freeJdcStr(&typeStr);
	return SUCCESS_JDC;
}