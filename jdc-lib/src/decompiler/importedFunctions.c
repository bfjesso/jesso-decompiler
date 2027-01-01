#include "importedFunctions.h"
#include "decompilationUtils.h"
#include "functions.h"
#include "functionCalls.h"
#include "conditions.h"
#include "localRegVars.h"
#include "returnStatements.h"

enum JdcStatus setArgsAndReturnTypesOfCalledImports(struct DecompilationParameters* params, struct Function* func)
{
	params->currentFunc = func;

	int32_t numOfPlatformRegArgs = getNumOfPlatformRegArgs(params->fileFormat);
	const enum Register* platformRegArgs = getPlatformRegArgs(params->fileFormat);

	struct DataType guessedReturnType = { 0 };
	guessedReturnType.primitiveType = getAddressPrimitive(params->isa);

	for (int32_t i = func->firstInstructionIndex; i <= func->lastInstructionIndex; i++)
	{
		uint64_t calledAddress = resolveJmpChain(params, i);
		if (calledAddress != 0)
		{
			int32_t importIndex = getImportIndexByAddress(params, calledAddress);
			if (importIndex != -1)
			{
				struct ImportedFunction* importedFunction = &params->imports[importIndex];

				if (isRegisterAccessedBeforeInit(params, i + 1, func->lastInstructionIndex, AX_X86_REG, 0, 0) ||
					(checkForReturnStatement(params, i) && compareRegisters(func->returnReg, AX_X86_REG)))
				{
					importedFunction->function.returnType = guessedReturnType;
					importedFunction->function.returnReg = AX_X86_REG;
				}

				int32_t numOfPushes = 0;
				for (int32_t j = i - 1; j >= func->firstInstructionIndex; j--)
				{
					struct DisassembledInstruction* instruction = &params->instructions[j];
					if (isOpcodeCall(instruction->opcode) || isOpcodeJmp(instruction->opcode) ||
						getConditionFromLastBodyInstruction(params, j) ||
						(instruction->opcode == SUB_X86 && compareRegisters(instruction->operands[0].reg, SP_X86_REG)))
					{
						break;
					}

					// reg args
					for (int32_t k = 0; k < numOfPlatformRegArgs; k++)
					{
						enum Register specificReg = NO_REG;
						bool overwrites = false;
						if (doesInstructionModifyRegister(params, j, platformRegArgs[k], &specificReg, &overwrites) && overwrites)
						{
							struct DataType dataType = { 0 };
							if (ERROR_JDC == getRegisterDataType(instruction, -1, specificReg, &dataType))
							{
								return ERROR_JDC;
							}

							params->currentFunc = &importedFunction->function;
							if (ERROR_JDC == addRegVar(params, &dataType, true, specificReg))
							{
								return ERROR_JDC;
							}
						}
					}

					// stack args
					if (instruction->opcode == PUSH_X86)
					{
						if (instruction->operands[0].type == REGISTER_OPERAND && isRegisterPointer(instruction->operands[0].reg))
						{
							continue;
						}

						struct DataType dataType = { 0 };
						if (ERROR_JDC == getOperandDataType(instruction, &instruction->operands[0], &dataType))
						{
							return ERROR_JDC;
						}

						int64_t offsetFromInitSP = 0;
						if (instruction->opcode == CALL_NEAR_X86)
						{
							offsetFromInitSP = params->isa == X86_64_ISA ? 8 : 4; // instruction ptr is pushed
						}

						for (int32_t k = 0; k < numOfPushes; k++)
						{
							offsetFromInitSP += getPrimitiveTypeSize(importedFunction->function.stackVars[k].dataType.primitiveType);
						}

						if (ERROR_JDC == addStackVar(&importedFunction->function, offsetFromInitSP, true, &dataType))
						{
							return ERROR_JDC;
						}

						numOfPushes++;
					}
				}
			}
		}
	}

	return SUCCESS_JDC;
}