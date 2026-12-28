#include "conditions.h"
#include "functions.h"
#include "functionCalls.h"
#include "decompilationUtils.h"
#include "returnStatements.h"
#include "expressions.h"
#include "assignment.h"

enum JdcStatus getAllConditions(struct DecompilationParameters* params)
{
	int32_t combinationCount = 0;
	bool stopCombination = false;
	for (int32_t i = params->currentFunc->firstInstructionIndex; i <= params->currentFunc->lastInstructionIndex; i++)
	{
		struct DisassembledInstruction* instruction = &(params->instructions[i]);
		if (isOpcodeJcc(instruction->opcode) || isOpcodeJmp(instruction->opcode))
		{
			uint64_t dstAddress = getJmpDst(params, i);
			int32_t dstIndex = findInstructionByAddress(params->instructions, params->numOfInstructions, dstAddress);

			if (dstIndex == -1 || dstIndex == i + 1 ||
				checkForUnknownFunctionCall(params, i) || checkForKnownFunctionCall(params, i, 0))
			{
				continue;
			}
			else if (dstIndex < params->currentFunc->firstInstructionIndex || dstIndex > params->currentFunc->lastInstructionIndex)
			{
				if (ERROR_JDC == handleConditionsResize(params))
				{
					return ERROR_JDC;
				}

				struct Condition* currentCondition = &params->currentFunc->conditions[params->currentFunc->numOfConditions];
				currentCondition->jccIndex = i;
				currentCondition->dstIndex = dstIndex;
				currentCondition->firstBodyIndex = -1;
				currentCondition->lastBodyIndex = -1;
				currentCondition->connectedUpperConditionIndex = -1;
				currentCondition->connectedLowerConditionIndex = -1;
				currentCondition->conditionType = JUMP_OUT_CT;
				params->currentFunc->numOfConditions++;
				continue;
			}
			else if (i == dstIndex) // inf loop
			{
				if (ERROR_JDC == handleConditionsResize(params))
				{
					return ERROR_JDC;
				}

				struct Condition* currentCondition = &params->currentFunc->conditions[params->currentFunc->numOfConditions];
				currentCondition->jccIndex = i;
				currentCondition->dstIndex = dstIndex;
				currentCondition->firstBodyIndex = -1;
				currentCondition->lastBodyIndex = -1;
				currentCondition->connectedUpperConditionIndex = -1;
				currentCondition->connectedLowerConditionIndex = -1;
				currentCondition->conditionType = isOpcodeJcc(instruction->opcode) ? CONDITIONAL_GOTO_CT : UNCONDITIONAL_GOTO_CT;
				params->currentFunc->numOfConditions++;
				continue;
			}

			if (isOpcodeJmp(instruction->opcode))
			{
				if (checkForReturnStatement(params, i))
				{
					continue;
				}

				int32_t start = i;
				int32_t end = dstIndex;
				if (start > end)
				{
					start = dstIndex;
					end = i;
				}
				bool doesJmpSkipNothing = true;
				for (int32_t j = start + 1; j < end; j++)
				{
					if (!doesInstructionDoNothing(&params->instructions[j]))
					{
						doesJmpSkipNothing = false;
						break;
					}
				}
				if (doesJmpSkipNothing)
				{
					continue;
				}

				if (ERROR_JDC == handleConditionsResize(params))
				{
					return ERROR_JDC;
				}

				struct Condition* currentCondition = &params->currentFunc->conditions[params->currentFunc->numOfConditions];
				currentCondition->jccIndex = i;
				currentCondition->dstIndex = dstIndex;
				if (dstIndex > i)
				{
					currentCondition->firstBodyIndex = i + 1;
					currentCondition->lastBodyIndex = dstIndex - 1;
					currentCondition->conditionType = UNCONDITIONAL_GOTO_CT;
				}
				else
				{
					currentCondition->firstBodyIndex = dstIndex;
					currentCondition->lastBodyIndex = i - 1;
					currentCondition->conditionType = DO_WHILE_CT; // infinite loop
				}

				currentCondition->connectedUpperConditionIndex = -1;
				currentCondition->connectedLowerConditionIndex = -1;
				params->currentFunc->numOfConditions++;
				continue;
			}

			// the jmp chain result should only be used for conditional gotos and conditional returns
			int32_t dstJmpChainIndex = findInstructionByAddress(params->instructions, params->numOfInstructions, resolveJmpChain(params, i));
			if (dstJmpChainIndex == -1)
			{
				dstJmpChainIndex = dstIndex;
			}

			// if the conditions ends with a jmp, this will get the index of the instruction jumped to by that jmp
			int32_t exitIndex = -1;
			if (dstIndex > 0 && isOpcodeJmp(params->instructions[dstIndex - 1].opcode))
			{
				exitIndex = findInstructionByAddress(params->instructions, params->numOfInstructions, resolveJmpChain(params, dstIndex - 1));
				if (exitIndex < params->currentFunc->firstInstructionIndex || exitIndex > params->currentFunc->lastInstructionIndex)
				{
					exitIndex = -1;
				}
			}

			struct Condition* lastCondition = 0;
			if (params->currentFunc->numOfConditions > 0)
			{
				lastCondition = &params->currentFunc->conditions[params->currentFunc->numOfConditions - 1];
			}

			// a series of Jcc instructions that have the same destination are combined with a logical AND
			// if the series ends with a Jcc that does not have the same destination, then if the instruction immediatly before the destination of the previous Jcc is the this Jcc, they are all combined with a logical OR

			// this is assuming that the condition is inverted, which means that if the jmp is taken then the body is not executed. this is how regular if statements are decompiled.
			// if the condition is not inverted, then OR and AND are switched

			if (lastCondition && dstIndex == lastCondition->dstIndex && !stopCombination)
			{
				if (ERROR_JDC == handleCombinedJccResize(lastCondition))
				{
					return ERROR_JDC;
				}

				lastCondition->combinedJccIndexes[combinationCount] = i;
				lastCondition->combinedJccsLogicType = AND_LT;
				combinationCount++;

				lastCondition->numOfCombinedJccs = combinationCount;
			}
			else if (lastCondition && lastCondition->conditionType != CONDITIONAL_RETURN_CT &&
				lastCondition->dstIndex - 1 == i && dstIndex > i && !stopCombination)
			{
				if (ERROR_JDC == handleCombinedJccResize(lastCondition))
				{
					return ERROR_JDC;
				}

				lastCondition->combinedJccIndexes[combinationCount] = i;
				lastCondition->combinedJccsLogicType = OR_LT;
				lastCondition->dstIndex = dstIndex;
				lastCondition->exitIndex = exitIndex;
				lastCondition->lastBodyIndex = dstIndex - 1;
				combinationCount++;

				lastCondition->numOfCombinedJccs = combinationCount;
			}
			else
			{
				if (ERROR_JDC == handleConditionsResize(params))
				{
					return ERROR_JDC;
				}

				struct Condition* currentCondition = &params->currentFunc->conditions[params->currentFunc->numOfConditions];
				currentCondition->jccIndex = i;
				currentCondition->dstIndex = dstIndex;
				currentCondition->exitIndex = exitIndex;
				currentCondition->connectedUpperConditionIndex = -1;
				currentCondition->connectedLowerConditionIndex = -1;

				// setting the type
				if (doesInstructionLeadStraightToReturn(params, dstJmpChainIndex))
				{
					currentCondition->conditionType = CONDITIONAL_RETURN_CT;
					currentCondition->dstIndex = dstJmpChainIndex;
					currentCondition->firstBodyIndex = -1;
					currentCondition->lastBodyIndex = -1;
				}
				else if (dstIndex < i)
				{
					currentCondition->conditionType = DO_WHILE_CT;
					currentCondition->firstBodyIndex = dstIndex;
					currentCondition->lastBodyIndex = i - 1;
				}
				else if (exitIndex != -1 && exitIndex == i - 1) // checks if the exitIndex is to the instruction before the Jcc, which is assumed to be the comparisson instruction
				{
					currentCondition->conditionType = WHILE_CT;
					currentCondition->firstBodyIndex = i + 1;
					currentCondition->lastBodyIndex = dstIndex - 1;
				}
				else
				{
					currentCondition->conditionType = IF_CT;
					currentCondition->firstBodyIndex = i + 1;
					currentCondition->lastBodyIndex = dstIndex - 1;
				}

				combinationCount = 0;
				stopCombination = false;
				params->currentFunc->numOfConditions++;
			}
		}
		else if (params->currentFunc->numOfConditions > 0 && !isOpcodeCmp(instruction->opcode) && instruction->opcode != TEST_X86) // the Jccs cant be combined into one condition if there is other code that runs between them.
		{
			stopCombination = true;
		}
	}

	// handling else ifs and elses
	int32_t ogNumOfConditions = params->currentFunc->numOfConditions;
	for (int32_t i = 0; i < ogNumOfConditions; i++)
	{
		struct Condition* cond1 = &params->currentFunc->conditions[i];
		if ((cond1->conditionType == IF_CT || cond1->conditionType == ELSE_IF_CT) && cond1->exitIndex > cond1->dstIndex)
		{
			bool foundElseIf = false;
			for (int32_t j = i + 1; j < ogNumOfConditions; j++)
			{
				struct Condition* cond2 = &params->currentFunc->conditions[j];
				if (cond2->conditionType == IF_CT &&
					cond1->exitIndex == cond2->exitIndex &&
					cond1->dstIndex + 1 == cond2->jccIndex)
				{
					cond1->connectedLowerConditionIndex = j;
					cond2->connectedUpperConditionIndex = i;
					cond2->conditionType = ELSE_IF_CT;
					foundElseIf = true;
					break;
				}
			}

			// adding else condition
			if (!foundElseIf)
			{
				if (!doesInstructionLeadStraightToReturn(params, cond1->exitIndex))
				{
					if (ERROR_JDC == handleConditionsResize(params))
					{
						return ERROR_JDC;
					}

					cond1 = &params->currentFunc->conditions[i]; // needs to be updated due to reallocation

					struct Condition* elseCond = &params->currentFunc->conditions[params->currentFunc->numOfConditions];
					cond1->connectedLowerConditionIndex = params->currentFunc->numOfConditions;
					params->currentFunc->numOfConditions++;

					elseCond->conditionType = ELSE_CT;
					elseCond->jccIndex = cond1->dstIndex - 1;
					elseCond->dstIndex = cond1->exitIndex;
					elseCond->firstBodyIndex = cond1->dstIndex;
					elseCond->lastBodyIndex = cond1->exitIndex - 1;
					elseCond->connectedUpperConditionIndex = i;
					elseCond->connectedLowerConditionIndex = -1;
				}
			}
		}
	}

	// checking for overlapping conditions which need to be handled as go to
	int32_t conditionToMakeGoToIndex = -1;
	do
	{
		// the conditions that overlap with the most conditions are set to gotos first because this minimizes the total amount of conditional gotos.
		conditionToMakeGoToIndex = -1;
		int32_t maxNumOfOverlapping = 0;
		for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
		{
			struct Condition* cond = &params->currentFunc->conditions[i];
			if (isConditionDirectJmp(cond) || cond->conditionType == DO_WHILE_CT)
			{
				continue;
			}

			int32_t numOfOverlappingConditions = getNumOfOverlappingConditions(params, cond); // this is how many conditions cond overlaps with
			if (numOfOverlappingConditions > maxNumOfOverlapping)
			{
				maxNumOfOverlapping = numOfOverlappingConditions;
				conditionToMakeGoToIndex = i;
			}
		}

		if (conditionToMakeGoToIndex != -1)
		{
			struct Condition* conditionToMakeGoTo = &params->currentFunc->conditions[conditionToMakeGoToIndex];

			if (conditionToMakeGoTo->connectedLowerConditionIndex != -1)
			{
				struct Condition* connectedLowerCond = &params->currentFunc->conditions[conditionToMakeGoTo->connectedLowerConditionIndex];
				if (connectedLowerCond->conditionType == ELSE_CT)
				{
					removeCondition(params, conditionToMakeGoTo->connectedLowerConditionIndex);
				}
				else if (connectedLowerCond->conditionType == ELSE_IF_CT)
				{
					connectedLowerCond->conditionType = IF_CT;
					connectedLowerCond->connectedUpperConditionIndex = -1;
				}

				conditionToMakeGoTo->connectedLowerConditionIndex = -1;
			}

			if (conditionToMakeGoTo->connectedUpperConditionIndex != -1)
			{
				struct Condition* connectedUpperCond = &params->currentFunc->conditions[conditionToMakeGoTo->connectedUpperConditionIndex];
				connectedUpperCond->connectedLowerConditionIndex = -1;
				conditionToMakeGoTo->connectedUpperConditionIndex = -1;
			}

			if (conditionToMakeGoTo->conditionType == ELSE_CT)
			{
				removeCondition(params, conditionToMakeGoToIndex);
			}
			else
			{
				conditionToMakeGoTo->conditionType = CONDITIONAL_GOTO_CT;
			}
		}
	} while (conditionToMakeGoToIndex != -1);

	// setting unconditional jmp types and removing the ones that are part of other conditions
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* unconditionalGoto = &params->currentFunc->conditions[i];
		if (unconditionalGoto->conditionType == UNCONDITIONAL_GOTO_CT)
		{
			for (int32_t j = 0; j < params->currentFunc->numOfConditions; j++)
			{
				if (j == i)
				{
					continue;
				}

				struct Condition* cond = &params->currentFunc->conditions[j];

				if (unconditionalGoto->jccIndex == cond->jccIndex ||
					(unconditionalGoto->jccIndex == cond->dstIndex - 1 && cond->conditionType == WHILE_CT))
				{
					removeCondition(params, i);
					break;
				}
				else if (cond->conditionType == WHILE_CT || cond->conditionType == DO_WHILE_CT)
				{
					if (unconditionalGoto->jccIndex >= cond->firstBodyIndex && unconditionalGoto->jccIndex <= cond->lastBodyIndex)
					{
						if (unconditionalGoto->dstIndex == cond->firstBodyIndex)
						{
							unconditionalGoto->conditionType = CONTINUE_CT;
							unconditionalGoto->firstBodyIndex = -1;
							unconditionalGoto->lastBodyIndex = -1;
							break;
						}
						else if (unconditionalGoto->dstIndex == cond->lastBodyIndex + 1)
						{
							unconditionalGoto->conditionType = BREAK_CT;
							unconditionalGoto->firstBodyIndex = -1;
							unconditionalGoto->lastBodyIndex = -1;
							break;
						}
					}
				}
			}
		}
	}

	return SUCCESS_JDC;
}

static int32_t getNumOfOverlappingConditions(struct DecompilationParameters* params, struct Condition* cond1)
{
	int32_t result = 0;
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* cond2 = &params->currentFunc->conditions[i];
		if (cond1 == cond2 || cond1->connectedUpperConditionIndex == i || cond1->connectedLowerConditionIndex == i || isConditionDirectJmp(cond2))
		{
			continue;
		}

		if ((cond1->jccIndex < cond2->firstBodyIndex || cond1->jccIndex > cond2->lastBodyIndex) &&
			cond1->dstIndex >= cond2->firstBodyIndex && cond1->dstIndex <= cond2->lastBodyIndex)
		{
			result++;
		}
		else if ((cond1->dstIndex < cond2->firstBodyIndex || cond1->dstIndex > cond2->lastBodyIndex) &&
			cond1->jccIndex >= cond2->firstBodyIndex && cond1->jccIndex <= cond2->lastBodyIndex)
		{
			result++;
		}
	}

	return result;
}

static enum JdcStatus handleConditionsResize(struct DecompilationParameters* params)
{
	if (params->currentFunc->numOfConditions % 5 == 0)
	{
		struct Condition* newConditions = (struct Condition*)realloc(params->currentFunc->conditions, (params->currentFunc->numOfConditions + 5) * sizeof(struct Condition));
		if (!newConditions)
		{
			return ERROR_JDC;

		}

		params->currentFunc->conditions = newConditions;
		memset(params->currentFunc->conditions + params->currentFunc->numOfConditions, 0, sizeof(struct Condition) * 5);
	}

	return SUCCESS_JDC;
}

static enum JdcStatus removeCondition(struct DecompilationParameters* params, int32_t conditionIndex)
{
	if (conditionIndex < 0 || conditionIndex >= params->currentFunc->numOfConditions)
	{
		return ERROR_JDC;
	}

	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* cond = &params->currentFunc->conditions[i];

		if (cond->connectedUpperConditionIndex > conditionIndex)
		{
			cond->connectedUpperConditionIndex--;
		}
		else if (cond->connectedUpperConditionIndex == conditionIndex)
		{
			cond->connectedUpperConditionIndex = -1;
		}

		if (cond->connectedLowerConditionIndex > conditionIndex)
		{
			cond->connectedLowerConditionIndex--;
		}
		else if (cond->connectedLowerConditionIndex == conditionIndex)
		{
			cond->connectedLowerConditionIndex = -1;
		}
	}

	if (conditionIndex + 1 < params->currentFunc->numOfConditions)
	{
		struct Condition* cond = &params->currentFunc->conditions[conditionIndex];
		struct Condition* nextCond = &params->currentFunc->conditions[conditionIndex + 1];
		memcpy(cond, nextCond, (params->currentFunc->numOfConditions - (conditionIndex + 1)) * sizeof(struct Condition));
	}

	params->currentFunc->numOfConditions--;

	struct Condition* newConditions = (struct Condition*)realloc(params->currentFunc->conditions, params->currentFunc->numOfConditions * sizeof(struct Condition));
	if (!newConditions)
	{
		return ERROR_JDC;
	}

	params->currentFunc->conditions = newConditions;
	return SUCCESS_JDC;
}

static enum JdcStatus handleCombinedJccResize(struct Condition* condition)
{
	if (condition->numOfCombinedJccs % 5 == 0)
	{
		int32_t* newCombinedJccIndexes = (int32_t*)realloc(condition->combinedJccIndexes, (condition->numOfCombinedJccs + 5) * sizeof(int32_t));
		if (!newCombinedJccIndexes)
		{
			return ERROR_JDC;
		}

		condition->combinedJccIndexes = newCombinedJccIndexes;
	}

	return SUCCESS_JDC;
}

enum JdcStatus decompileConditionEnds(struct DecompilationParameters* params, int32_t instructionIndex, bool* isInUnreachableStateRef, struct JdcStr* result)
{
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* condition = &params->currentFunc->conditions[i];
		if (isConditionDirectJmp(condition) || condition->indentLevel != params->numOfIndents)
		{
			continue;
		}

		if (instructionIndex == condition->lastBodyIndex)
		{
			if (ERROR_JDC == decompileCondition(params, i, 0, result))
			{
				return ERROR_JDC;
			}

			if (isInUnreachableStateRef) { *isInUnreachableStateRef = false; }

			i = -1; // the loop needs to restart in order to recheck condition->indentLevel
		}
	}

	return SUCCESS_JDC;
}

enum JdcStatus decompileConditionStarts(struct DecompilationParameters* params, int32_t instructionIndex, bool* isInUnreachableStateRef, struct JdcStr* result)
{
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* condition = &params->currentFunc->conditions[i];
		if (!isConditionDirectJmp(condition) && instructionIndex == condition->firstBodyIndex)
		{
			if (ERROR_JDC == decompileCondition(params, i, 1, result))
			{
				return ERROR_JDC;
			}

			condition->indentLevel = params->numOfIndents;
		}
	}

	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* condition = &params->currentFunc->conditions[i];
		if ((condition->conditionType == CONDITIONAL_GOTO_CT || condition->conditionType == UNCONDITIONAL_GOTO_CT) &&
			instructionIndex == condition->dstIndex)
		{
			params->numOfIndents--;
			addDecompiledLine(params, result, instructionIndex, "label_%llX:", params->instructions[instructionIndex].address - params->imageBase);
			params->numOfIndents++;
			break;
		}
	}

	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* condition = &params->currentFunc->conditions[i];
		if (isConditionDirectJmp(condition) && instructionIndex == condition->jccIndex)
		{
			if (ERROR_JDC == decompileCondition(params, i, 1, result))
			{
				return ERROR_JDC;
			}

			condition->indentLevel = params->numOfIndents;

			if (isInUnreachableStateRef && isOpcodeJmp(params->instructions[condition->jccIndex].opcode))
			{
				*isInUnreachableStateRef = true;
			}
		}
	}

	return SUCCESS_JDC;
}

static enum JdcStatus decompileCondition(struct DecompilationParameters* params, int32_t conditionIndex, bool decompileStart, struct JdcStr* result)
{
	struct Condition* condition = &params->currentFunc->conditions[conditionIndex];

	if (decompileStart)
	{
		if (condition->conditionType == DO_WHILE_CT)
		{
			addDecompiledLine(params, result, condition->firstBodyIndex, "do");
			addDecompiledLine(params, result, condition->firstBodyIndex, "{");
			params->numOfIndents++;
			return SUCCESS_JDC;
		}
		else if (condition->conditionType == ELSE_CT)
		{
			addDecompiledLine(params, result, condition->jccIndex, "else");
			addDecompiledLine(params, result, condition->jccIndex, "{");
			params->numOfIndents++;
			return SUCCESS_JDC;
		}
		else if (condition->conditionType == UNCONDITIONAL_GOTO_CT)
		{
			addDecompiledLine(params, result, condition->jccIndex, "goto label_%llX;", params->instructions[condition->dstIndex].address - params->imageBase);
			return SUCCESS_JDC;
		}
		else if (condition->conditionType == CONTINUE_CT)
		{
			addDecompiledLine(params, result, condition->jccIndex, "continue;");
			return SUCCESS_JDC;
		}
		else if (condition->conditionType == BREAK_CT)
		{
			addDecompiledLine(params, result, condition->jccIndex, "break;");
			return SUCCESS_JDC;
		}
		else if (condition->conditionType == JUMP_OUT_CT && isOpcodeJmp(params->instructions[condition->jccIndex].opcode))
		{
			addDecompiledLine(params, result, condition->jccIndex, "jumpOut(0x%llX);", params->instructions[condition->dstIndex].address);
			return SUCCESS_JDC;
		}
	}
	else if (condition->conditionType != DO_WHILE_CT)
	{
		params->numOfIndents--;
		addDecompiledLine(params, result, condition->lastBodyIndex, "}");
		return SUCCESS_JDC;
	}

	// invert condition menas that if the jmp is taken, then the body is not executed. combinedJccsLogicType is set assuming that invertCondition is true
	bool invertCondition = condition->conditionType == IF_CT || condition->conditionType == ELSE_IF_CT || condition->conditionType == WHILE_CT;

	struct JdcStr conditionExpression = initializeJdcStr();
	if (condition->combinedJccsLogicType == OR_LT)
	{
		if (ERROR_JDC == decompileComparison(params, condition->jccIndex, !invertCondition, &conditionExpression))
		{
			freeJdcStr(&conditionExpression);
			return ERROR_JDC;
		}

		for (int32_t i = 0; i < condition->numOfCombinedJccs; i++)
		{
			bool invertOperator = i == (condition->numOfCombinedJccs - 1);
			if (!invertCondition)
			{
				invertOperator = !invertOperator;
			}

			struct JdcStr currentConditionExpression = initializeJdcStr();
			if (ERROR_JDC == decompileComparison(params, condition->combinedJccIndexes[i], invertOperator, &currentConditionExpression))
			{
				freeJdcStr(&currentConditionExpression);
				freeJdcStr(&conditionExpression);
				return ERROR_JDC;
			}

			addAssociatedInstruction(params->currentFunc, condition->combinedJccIndexes[i]);

			strcatJdc(&conditionExpression, invertCondition ? " || " : " && ");
			strcatJdc(&conditionExpression, currentConditionExpression.buffer);
			freeJdcStr(&currentConditionExpression);
		}
	}
	else
	{
		if (ERROR_JDC == decompileComparison(params, condition->jccIndex, invertCondition, &conditionExpression)) // this needs to run if combinedJccsLogicType is either AND_LT or NONE_LT. if it is NONE_LT, the loop wont run because numOfCombinedJccs will be 0 
		{
			freeJdcStr(&conditionExpression);
			return ERROR_JDC;
		}

		for (int32_t i = 0; i < condition->numOfCombinedJccs; i++)
		{
			struct JdcStr currentConditionExpression = initializeJdcStr();
			if (ERROR_JDC == decompileComparison(params, condition->combinedJccIndexes[i], invertCondition, &currentConditionExpression))
			{
				freeJdcStr(&conditionExpression);
				freeJdcStr(&currentConditionExpression);
				return ERROR_JDC;
			}

			addAssociatedInstruction(params->currentFunc, condition->combinedJccIndexes[i]);

			strcatJdc(&conditionExpression, invertCondition ? " && " : " || ");
			strcatJdc(&conditionExpression, currentConditionExpression.buffer);
			freeJdcStr(&currentConditionExpression);
		}
	}

	if (condition->conditionType == IF_CT ||
		condition->conditionType == CONDITIONAL_GOTO_CT ||
		condition->conditionType == CONDITIONAL_RETURN_CT ||
		condition->conditionType == JUMP_OUT_CT)
	{
		addDecompiledLine(params, result, condition->jccIndex, "if (%s)", conditionExpression.buffer);
	}
	else if (condition->conditionType == ELSE_IF_CT)
	{
		addDecompiledLine(params, result, condition->jccIndex, "else if (%s)", conditionExpression.buffer);
	}
	else if (condition->conditionType == WHILE_CT)
	{
		addDecompiledLine(params, result, condition->jccIndex, "while (%s)", conditionExpression.buffer);
	}
	else if (condition->conditionType == DO_WHILE_CT)
	{
		params->numOfIndents--;
		addDecompiledLine(params, result, condition->jccIndex, "} while (%s);", conditionExpression.buffer);
		return freeJdcStr(&conditionExpression);
	}

	addDecompiledLine(params, result, condition->jccIndex, "{");
	params->numOfIndents++;

	if (condition->conditionType == CONDITIONAL_RETURN_CT)
	{
		if (ERROR_JDC == decompileReturnStatement(params, condition->jccIndex, 0, result))
		{
			return ERROR_JDC;
		}

		params->numOfIndents--;
		addDecompiledLine(params, result, condition->dstIndex, "}");
	}
	else if (condition->conditionType == CONDITIONAL_GOTO_CT)
	{
		addDecompiledLine(params, result, condition->jccIndex, "goto label_%llX;", params->instructions[condition->dstIndex].address - params->imageBase);
		params->numOfIndents--;
		addDecompiledLine(params, result, condition->jccIndex, "}");
	}
	else if (condition->conditionType == JUMP_OUT_CT)
	{
		addDecompiledLine(params, result, condition->jccIndex, "jumpOut(0x%llX);", params->instructions[condition->dstIndex].address);
		params->numOfIndents--;
		addDecompiledLine(params, result, condition->jccIndex, "}");
	}

	return freeJdcStr(&conditionExpression);
}

bool isConditionDirectJmp(struct Condition* condition)
{
	switch (condition->conditionType)
	{
	case CONDITIONAL_GOTO_CT:
	case UNCONDITIONAL_GOTO_CT:
	case CONDITIONAL_RETURN_CT:
	case BREAK_CT:
	case CONTINUE_CT:
	case JUMP_OUT_CT:
		return true;
	}

	return false;
}

struct Condition* getConditionFromDstInstruction(struct DecompilationParameters* params, int32_t instructionIndex)
{
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		if (instructionIndex == params->currentFunc->conditions[i].dstIndex)
		{
			return &params->currentFunc->conditions[i];
		}
	}

	return 0;
}

struct Condition* getConditionFromFirstBodyInstruction(struct DecompilationParameters* params, int32_t instructionIndex)
{
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* cond = &params->currentFunc->conditions[i];
		if (instructionIndex == cond->firstBodyIndex)
		{
			return cond;
		}
	}

	return 0;
}

struct Condition* getConditionFromLastBodyInstruction(struct DecompilationParameters* params, int32_t instructionIndex)
{
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		struct Condition* cond = &params->currentFunc->conditions[i];
		if (instructionIndex == cond->lastBodyIndex)
		{
			return cond;
		}
	}

	return 0;
}

int32_t getConditionChainFirstBodyInstruction(struct DecompilationParameters* params, struct Condition* condition)
{
	while (condition->connectedUpperConditionIndex != -1)
	{
		condition = &params->currentFunc->conditions[condition->connectedUpperConditionIndex];
	}

	return condition->firstBodyIndex;
}

int32_t getConditionChainLastBodyInstruction(struct DecompilationParameters* params, struct Condition* condition)
{
	while (condition->connectedLowerConditionIndex != -1)
	{
		condition = &params->currentFunc->conditions[condition->connectedLowerConditionIndex];
	}

	return condition->lastBodyIndex;
}

bool checkForConditionalReturn(struct DecompilationParameters* params, int32_t instructionIndex)
{
	for (int32_t i = 0; i < params->currentFunc->numOfConditions; i++)
	{
		if (instructionIndex == params->currentFunc->conditions[i].jccIndex && params->currentFunc->conditions[i].conditionType == CONDITIONAL_RETURN_CT)
		{
			return true;
		}
	}

	return false;
}