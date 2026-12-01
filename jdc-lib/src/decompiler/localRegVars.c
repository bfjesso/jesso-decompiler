#include "localRegVars.h"
#include "functions.h"
#include "conditions.h"
#include "assignment.h"
#include "returnStatements.h"

enum JdcStatus getAllLocalRegVars(struct DecompilationParameters* params)
{
	if (ERROR_JDC == getLocalRegVarsFromConditionalInstructions(params))
	{
		return ERROR_JDC;
	}

	if (ERROR_JDC == getLocalRegVarsFromConditions(params))
	{
		return ERROR_JDC;
	}

	if (ERROR_JDC == getTempLocalRegVars(params))
	{
		return ERROR_JDC;
	}

	return SUCCESS_JDC;
}

static enum JdcStatus getLocalRegVarsFromConditionalInstructions(struct DecompilationParameters* params)
{
	enum Register minReg = NO_REG;
	enum Register maxReg = NO_REG;
	if (ERROR_JDC == getArchitectureRegisters(params->isa, &minReg, &maxReg))
	{
		return ERROR_JDC;
	}

	// checking for individual instructions that conditionally modify a reg
	for (int32_t i = params->currentFunc->firstInstructionIndex; i <= params->currentFunc->lastInstructionIndex; i++)
	{
		for (int32_t modifiedReg = minReg; modifiedReg <= maxReg; modifiedReg++)
		{
			struct RegisterVariable* modifiedRegVar = getLocalRegVarByReg(params->currentFunc, modifiedReg);
			if (isRegisterPointer(modifiedReg) ||
				!doesInstructionConditionallyModifyRegister(params, i, modifiedReg))
			{
				continue;
			}

			if (!modifiedRegVar)
			{
				if (ERROR_JDC == addRegVar(params, 0, 0, modifiedReg))
				{
					return ERROR_JDC;
				}

				modifiedRegVar = &params->currentFunc->regVars[params->currentFunc->numOfRegVars - 1];
			}

			getLocalRegVarScope(params, i - 1, i + 1, modifiedRegVar);
			break;
		}
	}

	return SUCCESS_JDC;
}

static enum JdcStatus getLocalRegVarsFromConditions(struct DecompilationParameters* params)
{
	enum Register minReg = NO_REG;
	enum Register maxReg = NO_REG;
	if (ERROR_JDC == getArchitectureRegisters(params->isa, &minReg, &maxReg))
	{
		return ERROR_JDC;
	}

	// checking for registers that are modified in a condition
	bool modifiedRegs[NUM_OF_REGISTERS] = { 0 };
	bool initializedRegs[NUM_OF_REGISTERS] = { 0 };
	int32_t modificationIndexes[NUM_OF_REGISTERS] = { -1 };
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		memset(modifiedRegs, false, NUM_OF_REGISTERS);
		memset(initializedRegs, false, NUM_OF_REGISTERS);
		memset(modificationIndexes, -1, NUM_OF_REGISTERS);

		struct Condition* condition = &params->currentFunc->conditions[i];
		if (condition->firstBodyIndex != -1 && condition->lastBodyIndex != -1)
		{
			for (int32_t j = condition->firstBodyIndex; j <= condition->lastBodyIndex; j++)
			{
				struct Condition* cond = getConditionFromFirstBodyInstruction(params, j);
				if (cond && cond != condition && cond->lastBodyIndex > j && cond->lastBodyIndex <= condition->lastBodyIndex)
				{
					j = getConditionChainLastBodyInstruction(params, cond);
					continue;
				}

				if (checkForReturnStatement(params, j) || doesInstructionGenerateInterruptOrException(&params->instructions[j]))
				{
					memset(modifiedRegs, false, NUM_OF_REGISTERS); // no regs are accessed after the condition because execution doesnt continue
					break;
				}

				for (int32_t k = minReg; k <= maxReg; k++)
				{
					if (isRegisterPointer(k))
					{
						continue;
					}

					bool overwrites = 0;
					if (doesInstructionModifyRegister(params, j, k, 0, &overwrites))
					{
						modifiedRegs[k] = true;
						initializedRegs[k] = overwrites;
						modificationIndexes[k] = j;
					}
				}
			}

			// checking if the modified regs are accessed before being overwritten after the condition
			for (int32_t j = minReg; j <= maxReg; j++)
			{
				if (!modifiedRegs[j])
				{
					continue;
				}
				else if (initializedRegs[j] && condition->conditionType == DO_WHILE_CT) // a do while will run at least once. if the reg is initialized, it does not need to be a reg var
				{
					continue;
				}

				struct RegisterVariable* existingRegVar = getLocalRegVarByReg(params->currentFunc, j);

				if ((condition->conditionType == WHILE_CT || condition->conditionType == DO_WHILE_CT))
				{
					// if condition is a loop, it needs to check from the start of it to where the reg is last modified since the code can run more than once
					if (isRegisterAccessedBeforeInit(params, condition->firstBodyIndex, modificationIndexes[j] - 1, j, 1, 0))
					{
						if (existingRegVar)
						{
							getLocalRegVarScope(params, condition->firstBodyIndex - 1, condition->lastBodyIndex + 1, existingRegVar);
						}
						else
						{
							if (ERROR_JDC == addRegVar(params, 0, 0, j))
							{
								return ERROR_JDC;
							}

							struct RegisterVariable* newRegVar = &params->currentFunc->regVars[params->currentFunc->numOfRegVars - 1];
							getLocalRegVarScope(params, condition->firstBodyIndex - 1, condition->lastBodyIndex + 1, newRegVar);
						}


						continue;
					}
				}

				int32_t firstChainBodyIndex = getConditionChainFirstBodyInstruction(params, condition);
				int32_t lastChainBodyIndex = getConditionChainLastBodyInstruction(params, condition);
				if (isRegisterAccessedBeforeInit(params, lastChainBodyIndex + 1, params->currentFunc->lastInstructionIndex, j, 0, 0))
				{
					if (existingRegVar)
					{
						getLocalRegVarScope(params, firstChainBodyIndex - 1, lastChainBodyIndex + 1, existingRegVar);
					}
					else
					{
						if (ERROR_JDC == addRegVar(params, 0, 0, j))
						{
							return ERROR_JDC;
						}

						struct RegisterVariable* newRegVar = &params->currentFunc->regVars[params->currentFunc->numOfRegVars - 1];
						getLocalRegVarScope(params, firstChainBodyIndex - 1, lastChainBodyIndex + 1, newRegVar);
					}
				}
			}
		}
	}

	return SUCCESS_JDC;
}

static enum JdcStatus getTempLocalRegVars(struct DecompilationParameters* params)
{
	// these are reg vars that contain the value of another variable before it changes

	enum Register minReg = NO_REG;
	enum Register maxReg = NO_REG;
	if (ERROR_JDC == getArchitectureRegisters(params->isa, &minReg, &maxReg))
	{
		return ERROR_JDC;
	}

	bool addedNewRegVar = false;
	do
	{
		addedNewRegVar = false;
		for (int32_t i = params->currentFunc->firstInstructionIndex; i <= params->currentFunc->lastInstructionIndex; i++)
		{
			struct DisassembledInstruction* instruction = &params->instructions[i];

			// this is checking for instructions that modify multiple things, and the order that the asignments are decompiled in maters
			if (checkForAnyAssignments(params, i))
			{
				for (int32_t statusFlag = CF_X86_REG; statusFlag <= OF_X86_REG; statusFlag++)
				{
					enum OpcodeMnemonic opcode = instruction->opcode;
					if (opcode == ADD_X86 || opcode == SUB_X86 || opcode == CMPXCHG_X86 ||
						(opcode == NEG_X86 && statusFlag == OF_X86_REG))
					{
						if (isRegisterAccessedBeforeInit(params, i + 1, params->currentFunc->lastInstructionIndex, statusFlag, 0, 0))
						{
							struct RegisterVariable* statusFlagVar = getLocalRegVarByReg(params->currentFunc, statusFlag);
							if (!statusFlagVar)
							{
								if (ERROR_JDC == addRegVar(params, 0, 0, statusFlag))
								{
									return ERROR_JDC;
								}

								statusFlagVar = &params->currentFunc->regVars[params->currentFunc->numOfRegVars - 1];
								addedNewRegVar = true;
							}

							getLocalRegVarScope(params, i, i + 1, statusFlagVar);
							break;
						}
					}
				}
			}

			// if a reg is modified using a regVar, and then that regVar is modified before the reg is overwritten again, the reg needs to also be a regVar
			for (int32_t modifiedReg = minReg; modifiedReg <= maxReg; modifiedReg++)
			{
				struct RegisterVariable* modifiedRegVar = getLocalRegVarByReg(params->currentFunc, modifiedReg);
				if (isRegisterPointer(modifiedReg) ||
					!doesInstructionModifyRegister(params, i, modifiedReg, 0, 0))
				{
					continue;
				}

				for (int32_t accessedReg = minReg; accessedReg <= maxReg; accessedReg++)
				{
					struct RegisterVariable* accessedRegVar = getLocalRegVarByReg(params->currentFunc, accessedReg);
					if (isRegisterPointer(accessedReg) ||
						!doesInstructionAccessRegister(params, i, accessedReg, 0, 0) || !accessedRegVar || !checkRegVarScope(params, accessedRegVar, i))
					{
						continue;
					}

					bool doesAccessedRegVarChange = false;
					int32_t scopeEndIndex = 0;
					for (int32_t j = i + 1; j <= params->currentFunc->lastInstructionIndex; j++)
					{
						bool overwrites = false;
						if (checkForReturnStatement(params, j) || doesInstructionGenerateInterruptOrException(&params->instructions[j]) ||
							(doesInstructionModifyRegister(params, j, modifiedReg, 0, &overwrites) && overwrites))
						{
							break;
						}

						if (!doesAccessedRegVarChange)
						{
							doesAccessedRegVarChange = doesInstructionModifyRegister(params, j, accessedReg, 0, 0);
						}
						else if (doesInstructionAccessRegister(params, j, modifiedReg, 1, 0))
						{
							scopeEndIndex = j;
						}
					}

					if (scopeEndIndex != 0)
					{
						if (!modifiedRegVar)
						{
							if (ERROR_JDC == addRegVar(params, 0, 0, modifiedReg))
							{
								return ERROR_JDC;
							}

							modifiedRegVar = &params->currentFunc->regVars[params->currentFunc->numOfRegVars - 1];
							addedNewRegVar = true;
						}

						addRegVarScope(modifiedRegVar, i, scopeEndIndex);
						break;
					}
				}
			}
		}
	} while (addedNewRegVar);

	return SUCCESS_JDC;
}

static void getLocalRegVarScope(struct DecompilationParameters* params, int32_t upperStart, int32_t lowerStart, struct RegisterVariable* regVar)
{
	int32_t startIndex = params->currentFunc->firstInstructionIndex - 1;
	int32_t endIndex = params->currentFunc->lastInstructionIndex + 1;

	for (int32_t i = upperStart; i >= params->currentFunc->firstInstructionIndex; i--)
	{
		struct Condition* condition = getConditionFromLastBodyInstruction(params, i);
		if (condition && i != upperStart && condition->conditionType != DO_WHILE_CT) // a do while loop will run atleast once
		{
			i = getConditionChainFirstBodyInstruction(params, condition);
			continue;
		}

		bool overwrites = false;
		if (doesInstructionModifyRegister(params, i, regVar->reg, 0, &overwrites) && overwrites)
		{
			startIndex = i;
			break;
		}
	}

	for (int32_t i = lowerStart; i <= params->currentFunc->lastInstructionIndex; i++)
	{
		struct Condition* condition = getConditionFromFirstBodyInstruction(params, i);
		if (condition && i != lowerStart && condition->conditionType != DO_WHILE_CT)
		{
			i = getConditionChainLastBodyInstruction(params, condition);
			continue;
		}

		if (doesInstructionAccessRegister(params, i, regVar->reg, 1, 0))
		{
			endIndex = i;
		}

		bool overwrites = false;
		if (doesInstructionModifyRegister(params, i, regVar->reg, 0, &overwrites) && overwrites)
		{
			if (endIndex == params->currentFunc->lastInstructionIndex + 1)
			{
				endIndex = i;
			}

			break;
		}
	}

	addRegVarScope(regVar, startIndex, endIndex);
}

bool isRegisterAccessedBeforeInit(struct DecompilationParameters* params, int32_t startInstructionIndex, int32_t lastInstructionIndex, enum Register reg, bool ignoreInitialization, int32_t callNum)
{
	// preventing recursive loop. this assumes it is accessed
	if (callNum > 9)
	{
		return true;
	}

	// this happens if the last instruction of the function also initializes the return reg. the start instruction index is incremented before isRegisterAccessedBeforeInit is called, so the loop here wont run
	if (startInstructionIndex > params->currentFunc->lastInstructionIndex && compareRegisters(params->currentFunc->returnReg, reg))
	{
		return true;
	}

	for (int32_t i = startInstructionIndex; i <= lastInstructionIndex; i++)
	{
		if (doesInstructionAccessRegister(params, i, reg, 1, 0))
		{
			return true;
		}

		if (!ignoreInitialization)
		{
			bool overwrites = false;
			if (doesInstructionModifyRegister(params, i, reg, 0, &overwrites) && overwrites)
			{
				return false;
			}
		}

		if (checkForReturnStatement(params, i))
		{
			if (compareRegisters(params->currentFunc->returnReg, reg))
			{
				return true;
			}

			return false;
		}

		struct DisassembledInstruction* instruction = &(params->instructions[i]);
		if (isOpcodeJmp(instruction->opcode) || isOpcodeJcc(instruction->opcode))
		{
			int32_t dstIndex = findInstructionByAddress(params->instructions, params->numOfInstructions, resolveJmpChain(params, i));
			if (dstIndex > i)
			{
				if (isOpcodeJcc(instruction->opcode))
				{
					if (isRegisterAccessedBeforeInit(params, i + 1, dstIndex - 1, reg, ignoreInitialization, callNum + 1))
					{
						return true;
					}
				}

				i = dstIndex - 1;
			}
		}
	}

	return false;
}