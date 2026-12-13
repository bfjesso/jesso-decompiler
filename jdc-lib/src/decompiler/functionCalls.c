#include "functionCalls.h"
#include "decompilationUtils.h"
#include "functions.h"
#include "expressions.h"
#include "dataTypes.h"
#include "conditions.h"

bool checkForKnownFunctionCall(struct DecompilationParameters* params, int32_t instructionIndex, struct Function** calleeRef)
{
	struct DisassembledInstruction* instruction = &(params->instructions[instructionIndex]);

	uint64_t calleeAddress = 0;
	if (isOpcodeCall(instruction->opcode) || isOpcodeJmp(instruction->opcode))
	{
		calleeAddress = resolveJmpChain(params, instructionIndex);
	}
	else if (instructionIndex == params->currentFunc->lastInstructionIndex && instructionIndex < params->numOfInstructions - 1 &&
		!isOpcodeReturn(instruction->opcode) && !doesInstructionGenerateInterruptOrException(instruction))
	{
		calleeAddress = params->instructions[instructionIndex + 1].address; // this is the case where the current function ends without a ret instruction and the following instruction is the begining of a new function
	}
	else
	{
		return false;
	}

	int32_t calleeIndex = findFunctionByAddress(params, calleeAddress);
	if (calleeIndex == -1)
	{
		return false;
	}

	if (calleeRef)
	{
		*calleeRef = &(params->functions[calleeIndex]);
	}

	return true;
}

enum JdcStatus decompileKnownFunctionCall(struct DecompilationParameters* params, int32_t callInstructionIndex, struct Function* callee, struct JdcStr* result)
{
	struct DisassembledInstruction* callInstruction = &(params->instructions[callInstructionIndex]);
	if (!isOpcodeCall(callInstruction->opcode) && !isOpcodeJmp(callInstruction->opcode))
	{
		// this is when the called function is just the next instruction
		callInstructionIndex++; // this instruction could pass an argument so callInstructionIndex needs to incremented
	}

	struct JdcStr decompiledCall = initializeJdcStr();

	struct ReturnedVariable* returnedVar = findReturnedVar(params->currentFunc, callInstruction->address);
	if (returnedVar != 0)
	{
		bool isReturnRegLocalVar = false;
		for (int32_t i = 0; i < params->currentFunc->numOfRegVars; i++)
		{
			struct RegisterVariable* regVar = &params->currentFunc->regVars[i];
			if (!regVar->isArgument && compareRegisters(regVar->reg, callee->returnReg) && checkRegVarScope(params, regVar, callInstructionIndex, true))
			{
				sprintfJdc(&decompiledCall, false, "%s = ", regVar->name.buffer);
				isReturnRegLocalVar = true;
				break;
			}
		}

		if (!isReturnRegLocalVar)
		{
			sprintfJdc(&decompiledCall, false, "%s = ", returnedVar->name.buffer);
		}
	}

	sprintfJdc(&decompiledCall, true, "%s(", callee->name.buffer);

	for (int32_t i = 0; i < callee->numOfRegVars; i++)
	{
		if (callee->regVars[i].isArgument)
		{
			struct JdcStr argStr = initializeJdcStr();
			if (ERROR_JDC == decompileRegister(params, callInstructionIndex, -1, callee->regVars[i].reg, true, false, false, false, &argStr, 0))
			{
				freeJdcStr(&argStr);
				return ERROR_JDC;
			}

			sprintfJdc(&decompiledCall, true, "%s, ", argStr.buffer);
			freeJdcStr(&argStr);
		}
	}

	for (int32_t i = 0; i < callee->numOfStackVars; i++)
	{
		if (callee->stackVars[i].isArgument)
		{
			struct StackVariable* stackArgContainer = 0;
			int32_t pushInstructionIndex = -1;
			if (!getStackArgInitializer(params, callInstructionIndex, callee->stackVars[i].offsetFromInitSP, &stackArgContainer, &pushInstructionIndex, 0))
			{
				struct JdcStr spStr = initializeJdcStrWithVal(params->isa == X86_64_ISA ? registerStrs[RSP_X86_REG] : registerStrs[ESP_X86_REG]);
				struct JdcStr dataTypeStr = initializeJdcStr();
				dataTypeToStr(callee->stackVars[i].dataType, params->useStdInt, &dataTypeStr);
				if (callee->stackVars[i].dataType.pointerLevel > 0)
				{
					sprintfJdc(&decompiledCall, true, "(%s)(%s + 0x%llX), ", dataTypeStr.buffer, spStr.buffer, callee->stackVars[i].offsetFromInitSP);
				}
				else
				{
					sprintfJdc(&decompiledCall, true, "*(%s*)(%s + 0x%llX), ", dataTypeStr.buffer, spStr.buffer, callee->stackVars[i].offsetFromInitSP);
				}

				freeJdcStr(&spStr);
				freeJdcStr(&dataTypeStr);
				continue;
			}

			if (stackArgContainer)
			{
				if (callee->stackVars[i].dataType.pointerLevel > 0 && stackArgContainer->dataType.pointerLevel == 0)
				{
					strcatJdc(&decompiledCall, "&");
				}

				sprintfJdc(&decompiledCall, true, "%s, ", stackArgContainer->name.buffer);
			}
			else if (pushInstructionIndex != -1)
			{
				addAssociatedInstruction(params->currentFunc, pushInstructionIndex);

				struct JdcStr argStr = initializeJdcStr();
				if (ERROR_JDC == decompileOperand(params, pushInstructionIndex, 0, true, false, &argStr))
				{
					freeJdcStr(&argStr);
					return ERROR_JDC;
				}

				sprintfJdc(&decompiledCall, true, "%s, ", argStr.buffer);
				freeJdcStr(&argStr);
			}
			else
			{
				return ERROR_JDC;
			}
		}
	}

	if (decompiledCall.buffer[strlen(decompiledCall.buffer) - 1] != '(')
	{
		decompiledCall.buffer[strlen(decompiledCall.buffer) - 2] = ')';
		decompiledCall.buffer[strlen(decompiledCall.buffer) - 1] = 0;
	}
	else
	{
		strcatJdc(&decompiledCall, ")");
	}

	addDecompiledLine(params, result, callInstructionIndex, "%s;", decompiledCall.buffer);
	freeJdcStr(&decompiledCall);
	return SUCCESS_JDC;
}

bool checkForUnknownFunctionCall(struct DecompilationParameters* params, int32_t instructionIndex)
{
	if (checkForKnownFunctionCall(params, instructionIndex, 0))
	{
		return false;
	}

	struct DisassembledInstruction* instruction = &(params->instructions[instructionIndex]);

	if (isOpcodeCall(instruction->opcode))
	{
		return true;
	}
	else if (instruction->opcode == JMP_NEAR_X86)
	{
		uint64_t calleeAddress = resolveJmpChain(params, instructionIndex);
		return (calleeAddress == 0) || (getImportIndexByAddress(params, calleeAddress) != -1);
	}

	return false;
}

enum JdcStatus decompileUnknownFunctionCall(struct DecompilationParameters* params, int32_t callInstructionIndex, struct JdcStr* result)
{
	struct DisassembledInstruction* callInstruction = &(params->instructions[callInstructionIndex]);
	uint64_t unknownFuncAddress = resolveJmpChain(params, callInstructionIndex);

	struct JdcStr decompiledCall = initializeJdcStr();

	struct ReturnedVariable* returnedVar = findReturnedVar(params->currentFunc, callInstruction->address);
	if (returnedVar != 0)
	{
		bool isReturnRegLocalVar = false;
		for (int32_t i = 0; i < params->currentFunc->numOfRegVars; i++)
		{
			struct RegisterVariable* regVar = &params->currentFunc->regVars[i];
			if (!regVar->isArgument && compareRegisters(regVar->reg, AX_X86_REG) && checkRegVarScope(params, regVar, callInstructionIndex, true))
			{
				sprintfJdc(&decompiledCall, false, "%s = ", regVar->name.buffer);
				isReturnRegLocalVar = true;
				break;
			}
		}

		if (!isReturnRegLocalVar)
		{
			sprintfJdc(&decompiledCall, false, "%s = ", returnedVar->name.buffer);
		}
	}

	int32_t numOfPlatformRegArgs = getNumOfPlatformRegArgs(params->fileFormat);
	const enum Register* platformRegArgs = getPlatformRegArgs(params->fileFormat);

	struct JdcStr regArgTypeStrs[MAX_NUM_PLATFORM_REG_ARGS] = { 0 };
	struct JdcStr decompiledRegArgs[MAX_NUM_PLATFORM_REG_ARGS] = { 0 };
	int32_t numOfRegArgs = 0;
	for (int32_t i = 0; i < numOfPlatformRegArgs; i++)
	{
		struct RegisterVariable* regVar = 0;
		decompiledRegArgs[i] = initializeJdcStr();
		if (!decompileRegister(params, callInstructionIndex, -1, platformRegArgs[i], false, false, true, false, &decompiledRegArgs[i], &regVar))
		{
			freeJdcStr(&decompiledRegArgs[i]);
			break;
		}

		regArgTypeStrs[i] = initializeJdcStr();
		if (regVar)
		{
			dataTypeToStr(regVar->dataType, params->useStdInt, &regArgTypeStrs[i]);
		}
		else
		{
			struct DataType dataType = { 0 };
			if (ERROR_JDC == getRegisterDataType(0, -1, platformRegArgs[i], &dataType))
			{
				return ERROR_JDC;
			}

			dataTypeToStr(dataType, params->useStdInt, &regArgTypeStrs[i]);
		}

		numOfRegArgs++;
	}

	const int32_t maxStackArgs = 10;
	struct JdcStr stackArgTypeStrs[10] = { 0 };
	struct JdcStr decompiledStackArgs[10] = { 0 };
	int32_t numOfStackArgs = 0;
	for (int32_t i = callInstructionIndex - 1; i >= params->currentFunc->firstInstructionIndex; i--)
	{
		struct Condition* condition = getConditionFromLastBodyInstruction(params, i);
		if (condition && condition->conditionType != DO_WHILE_CT)
		{
			i = getConditionChainFirstBodyInstruction(params, condition);
			continue;
		}

		struct DisassembledInstruction* instruction = &(params->instructions[i]);
		if (doesInstructionDoNothing(instruction))
		{
			continue;
		}

		int32_t calleeIndex = findFunctionByAddress(params, resolveJmpChain(params, i));
		if (calleeIndex != -1 && (getNumOfRegArgs(&params->functions[calleeIndex]) > 0 || getNumOfStackArgs(&params->functions[calleeIndex]) > 0))
		{
			break;
		}
		else if (checkForUnknownFunctionCall(params, i))
		{
			break;
		}

		if (numOfStackArgs < maxStackArgs && instruction->opcode == PUSH_X86)
		{
			if (instruction->operands[0].type == REGISTER_OPERAND && isRegisterPointer(instruction->operands[0].reg))
			{
				continue;
			}

			decompiledStackArgs[numOfStackArgs] = initializeJdcStr();
			if (decompileOperand(params, i, 0, false, false, &decompiledStackArgs[numOfStackArgs]))
			{
				struct DataType dataType = { 0 };
				if (ERROR_JDC == getOperandDataType(instruction->opcode, &instruction->operands[0], &dataType))
				{
					return ERROR_JDC;
				}

				stackArgTypeStrs[numOfStackArgs] = initializeJdcStr();
				dataTypeToStr(dataType, params->useStdInt, &stackArgTypeStrs[numOfStackArgs]);
				numOfStackArgs++;
				addAssociatedInstruction(params->currentFunc, i);
			}
		}
	}

	int32_t importIndex = getImportIndexByAddress(params, unknownFuncAddress);
	if (importIndex != -1)
	{
		sprintfJdc(&decompiledCall, true, "%s(", params->imports[importIndex].name.buffer);
	}
	else // func ptr
	{
		strcatJdc(&decompiledCall, "((");

		if (returnedVar != 0)
		{
			struct JdcStr returnTypeStr = initializeJdcStr();
			dataTypeToStr(returnedVar->dataType, params->useStdInt, &returnTypeStr);
			strcatJdc(&decompiledCall, returnTypeStr.buffer);
			freeJdcStr(&returnTypeStr);
		}
		else
		{
			strcatJdc(&decompiledCall, "void");
		}

		strcatJdc(&decompiledCall, " (*)("); // calling convention should go here

		for (int32_t i = 0; i < numOfPlatformRegArgs; i++)
		{
			if (regArgTypeStrs[i].buffer)
			{
				sprintfJdc(&decompiledCall, true, "%s, ", regArgTypeStrs[i].buffer);
			}
		}

		for (int32_t i = 0; i < numOfStackArgs; i++)
		{
			sprintfJdc(&decompiledCall, true, "%s, ", stackArgTypeStrs[i].buffer);
		}

		if (decompiledCall.buffer[strlen(decompiledCall.buffer) - 1] != '(')
		{
			decompiledCall.buffer[strlen(decompiledCall.buffer) - 2] = ')'; // removing the last comma
			decompiledCall.buffer[strlen(decompiledCall.buffer) - 1] = 0;
		}
		else
		{
			strcatJdc(&decompiledCall, ")");
		}

		strcatJdc(&decompiledCall, ")");

		struct JdcStr functionPointer = initializeJdcStr();
		if (ERROR_JDC == decompileOperand(params, callInstructionIndex, 0, true, false, &functionPointer))
		{
			for (int32_t k = 0; k < maxStackArgs; k++)
			{
				freeJdcStr(&stackArgTypeStrs[k]);
				freeJdcStr(&decompiledStackArgs[k]);
			}
			for (int32_t k = 0; k < numOfPlatformRegArgs; k++)
			{
				freeJdcStr(&regArgTypeStrs[k]);
				freeJdcStr(&decompiledRegArgs[k]);
			}

			return ERROR_JDC;
		}

		if (callInstruction->opcode == CALL_NEAR_X86 && callInstruction->operands[0].type == IMMEDIATE_OPERAND)
		{
			sprintfJdc(&decompiledCall, true, "(0x%llX + %s)", callInstruction->address, functionPointer.buffer);
		}
		else
		{
			sprintfJdc(&decompiledCall, true, "(%s)", functionPointer.buffer);
		}

		freeJdcStr(&functionPointer);

		strcatJdc(&decompiledCall, ")(");
	}

	for (int32_t i = 0; i < numOfPlatformRegArgs; i++)
	{
		if (decompiledRegArgs[i].buffer)
		{
			sprintfJdc(&decompiledCall, true, "%s, ", decompiledRegArgs[i].buffer);
			freeJdcStr(&regArgTypeStrs[i]);
			freeJdcStr(&decompiledRegArgs[i]);
		}
	}

	for (int32_t i = 0; i < numOfStackArgs; i++)
	{
		sprintfJdc(&decompiledCall, true, "%s, ", decompiledStackArgs[i].buffer);
		freeJdcStr(&stackArgTypeStrs[i]);
		freeJdcStr(&decompiledStackArgs[i]);
	}

	if (decompiledCall.buffer[strlen(decompiledCall.buffer) - 1] != '(')
	{
		decompiledCall.buffer[strlen(decompiledCall.buffer) - 2] = ')'; // removing the last comma
		decompiledCall.buffer[strlen(decompiledCall.buffer) - 1] = 0;
		strcatJdc(&decompiledCall, "; // arguments are guessed");
	}
	else
	{
		strcatJdc(&decompiledCall, ");");
	}

	addDecompiledLine(params, result, callInstructionIndex, "%s", decompiledCall.buffer);
	freeJdcStr(&decompiledCall);
	return SUCCESS_JDC;
}

int32_t getImportIndexByAddress(struct DecompilationParameters* params, uint64_t calleeAddress)
{
	if (calleeAddress == 0)
	{
		return -1;
	}

	for (int32_t i = 0; i < params->numOfImports; i++)
	{
		if (params->imports[i].address == calleeAddress)
		{
			return i;
		}
	}

	return -1;
}
