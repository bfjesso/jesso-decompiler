#include "decompilationUtils.h"
#include "functions.h"
#include "functionCalls.h"
#include "intrinsics.h"
#include "../file-handler/fileHandler.h"

// this is used for name validation and syntax highlighting
extern const char* keywordStrs[NUM_OF_KEYWORDS] =
{
	"if",
	"else",
	"for",
	"while",
	"do",
	"break",
	"continue",
	"switch",
	"case",
	"goto",
	"return"
};

enum JdcStatus addDecompiledLine(struct DecompilationParameters* params, struct JdcStr* decompiledFunction, int32_t associatedInstruction, const char* format, ...)
{
	for (int32_t i = 0; i < params->numOfIndents; i++)
	{
		strcatJdc(decompiledFunction, "\t");
	}

	va_list args;
	va_start(args, format);
	enum JdcStatus result = sprintfJdcArgs(decompiledFunction, true, format, args);
	va_end(args);

	strcatJdc(decompiledFunction, "\n");

	addAssociatedInstruction(params->currentFunc, associatedInstruction);
	params->currentFunc->numOfLines++;
	return result;
}

uint64_t getJmpDst(struct DecompilationParameters* params, int32_t startInstructionIndex)
{
	struct DisassembledInstruction* instruction = &params->instructions[startInstructionIndex];
	if (!isOpcodeJmp(instruction->opcode) && !isOpcodeJcc(instruction->opcode) && !isOpcodeCall(instruction->opcode))
	{
		return 0;
	}

	uint64_t dst = 0;
	if (!operandToValue(params, startInstructionIndex, &instruction->operands[0], &dst))
	{
		return 0;
	}

	if (instruction->opcode != JMP_FAR_X86 && instruction->opcode != CALL_FAR_X86 && instruction->operands[0].type == IMMEDIATE_OPERAND)
	{
		dst += instruction->address + (instruction->numOfBytes / params->addressability);
	}

	return dst;
}

static enum JdcStatus operandToValue(struct DecompilationParameters* params, int32_t startInstructionIndex, struct Operand* operand, uint64_t* result)
{
	if (operand->type == IMMEDIATE_OPERAND)
	{
		*result = operand->immediate.value;
		return SUCCESS_JDC;
	}
	else if (operand->type == MEMORY_OPERAND)
	{
		uint64_t address = 0;
		if (isRegisterInstructionPointer(operand->memoryAddress.reg)) // this needs to be checked here because of startInstructionIndex - 1 in regToValue call
		{
			address = params->instructions[startInstructionIndex].address + (params->instructions[startInstructionIndex].numOfBytes / params->addressability);
		}
		else if (operand->memoryAddress.reg != NO_REG)
		{
			uint64_t baseRegVal = 0;
			if (ERROR_JDC == regToValue(params, startInstructionIndex - 1, operand->memoryAddress.reg, &baseRegVal))
			{
				return ERROR_JDC;
			}

			address = baseRegVal;
		}

		address *= operand->memoryAddress.scale;

		if (isRegisterInstructionPointer(operand->memoryAddress.regDisplacement))
		{
			address += params->instructions[startInstructionIndex].address + (params->instructions[startInstructionIndex].numOfBytes / params->addressability);
		}
		else if (operand->memoryAddress.regDisplacement != NO_REG)
		{
			uint64_t displacementRegVal = 0;
			if (ERROR_JDC == regToValue(params, startInstructionIndex - 1, operand->memoryAddress.regDisplacement, &displacementRegVal))
			{
				return ERROR_JDC;
			}

			address += displacementRegVal;
		}

		address += operand->memoryAddress.constDisplacement;

		if (isOpcodeLEA(params->instructions[startInstructionIndex].opcode) ||
			isOpcodeJmp(params->instructions[startInstructionIndex].opcode) ||
			isOpcodeJcc(params->instructions[startInstructionIndex].opcode) ||
			isOpcodeCall(params->instructions[startInstructionIndex].opcode) ||
			getImportIndexByAddress(params, address) != -1) // the address that I store for imports is the table entry. when decompiling a function call, this table entry address is needed to check for the import
		{
			*result = address;
		}
		else
		{
			struct FileSection* section = 0;
			uint64_t fileOffset = rvaToFileOffset(params->sections, params->numOfSections, params->addressability, address - params->imageBase, &section);

			if (fileOffset == 0 || fileOffset >= params->numOfFileBytes || !section || section->type != INIT_DATA_FST || !section->isReadOnly)
			{
				return ERROR_JDC;
			}

			switch (operand->memoryAddress.ptrSize)
			{
			case 1:
				*result = *(uint8_t*)(params->fileBytes + fileOffset);
				break;
			case 2:
				*result = *(uint16_t*)(params->fileBytes + fileOffset);
				break;
			case 4:
				*result = *(uint32_t*)(params->fileBytes + fileOffset);
				break;
			case 8:
				*result = *(uint64_t*)(params->fileBytes + fileOffset);
				break;
			}
		}

		return SUCCESS_JDC;
	}
	else if (operand->type == REGISTER_OPERAND)
	{
		return regToValue(params, startInstructionIndex - 1, operand->reg, result);
	}

	return ERROR_JDC;
}

static enum JdcStatus regToValue(struct DecompilationParameters* params, int32_t startInstructionIndex, enum Register reg, uint64_t* result)
{
	if (reg == NO_REG)
	{
		return ERROR_JDC;
	}

	if (isRegisterInstructionPointer(reg))
	{
		*result = params->instructions[startInstructionIndex].address + params->instructions[startInstructionIndex].numOfBytes;
		return SUCCESS_JDC;
	}

	int32_t minInstructionIndex = params->currentFunc ? params->currentFunc->firstInstructionIndex : startInstructionIndex - 0x1000;
	for (int32_t i = startInstructionIndex; i >= minInstructionIndex && i >= 0; i--)
	{
		if ((isOpcodeMov(params->instructions[i].opcode) || isOpcodeLEA(params->instructions[i].opcode)) &&
			params->instructions[i].operands[0].type == REGISTER_OPERAND && compareRegisters(params->instructions[i].operands[0].reg, reg))
		{
			int32_t start = i;
			if (params->instructions[i].operands[1].type == REGISTER_OPERAND && compareRegisters(params->instructions[i].operands[0].reg, params->instructions[i].operands[1].reg))
			{
				start--;
			}

			return operandToValue(params, start, &(params->instructions[i].operands[1]), result);
		}
	}

	return ERROR_JDC;
}

uint64_t resolveJmpChain(struct DecompilationParameters* params, int32_t startInstructionIndex)
{
	uint64_t jmpAddress = getJmpDst(params, startInstructionIndex);
	if (jmpAddress == 0)
	{
		return 0;
	}

	int32_t instructionIndex = findInstructionByAddress(params->instructions, params->numOfInstructions, jmpAddress);
	if (instructionIndex != -1)
	{
		struct DisassembledInstruction* jmpInstruction = &(params->instructions[instructionIndex]);
		if (instructionIndex != startInstructionIndex && isOpcodeJmp(jmpInstruction->opcode))
		{
			uint64_t nextJmpAddress = resolveJmpChain(params, instructionIndex);
			if (nextJmpAddress != 0)
			{
				return nextJmpAddress;
			}
		}
	}

	return jmpAddress;
}

enum JdcStatus getJumpTable(struct DecompilationParameters* params, int32_t instructionIndex, struct JumpTable* result)
{
	struct DisassembledInstruction* jmpInstruction = &params->instructions[instructionIndex];

	if (jmpInstruction->opcode != JMP_NEAR_X86)
	{
		return ERROR_JDC;
	}

	if (jmpInstruction->operands[0].type == REGISTER_OPERAND && instructionIndex > 0)
	{
		enum Register targetReg = jmpInstruction->operands[0].reg;
		for (int32_t i = instructionIndex - 1; i >= 0; i--)
		{
			struct DisassembledInstruction* instruction = &params->instructions[i];

			// the actual value of targetReg will be an address of some instruction to jmp to, but this code is just looking for the address of the jmp table and not the value of targetReg
			if (instruction->opcode == MOV_X86 &&
				instruction->operands[0].type == REGISTER_OPERAND && compareRegisters(targetReg, instruction->operands[0].reg) &&
				instruction->operands[1].type == MEMORY_OPERAND && instruction->operands[1].memoryAddress.scale > 1)
			{
				uint64_t jmpTableAddress = instruction->operands[1].memoryAddress.constDisplacement;

				uint64_t regDisplacementVal = 0;
				if (ERROR_JDC == regToValue(params, i, instruction->operands[1].memoryAddress.regDisplacement, &regDisplacementVal))
				{
					return ERROR_JDC;
				}

				jmpTableAddress += regDisplacementVal;

				result->addressSize = instruction->operands[1].memoryAddress.ptrSize;
				result->jmpTableAddress = jmpTableAddress;
				result->jmpInstructionAddress = jmpInstruction->address;

				// checking for indirect table
				struct DisassembledInstruction* prevInstruction = &params->instructions[i - 1];
				if (prevInstruction->opcode == MOVZX_X86 &&
					prevInstruction->operands[0].type == REGISTER_OPERAND && compareRegisters(instruction->operands[1].memoryAddress.reg, prevInstruction->operands[0].reg) &&
					prevInstruction->operands[1].type == MEMORY_OPERAND)
				{
					uint64_t indirectTableAddress = prevInstruction->operands[1].memoryAddress.constDisplacement;

					regDisplacementVal = 0;
					if (ERROR_JDC == regToValue(params, i - 1, prevInstruction->operands[1].memoryAddress.regDisplacement, &regDisplacementVal))
					{
						return ERROR_JDC;
					}

					indirectTableAddress += regDisplacementVal;

					result->indirectTableAddress = indirectTableAddress;
				}
				else
				{
					result->indirectTableAddress = 0;
				}

				return SUCCESS_JDC;
			}
		}
	}
	else if (jmpInstruction->operands[0].type == MEMORY_OPERAND && jmpInstruction->operands[0].memoryAddress.scale > 1)
	{
		uint64_t jmpTableAddress = jmpInstruction->operands[0].memoryAddress.constDisplacement;

		uint64_t regDisplacementVal = 0;
		if (ERROR_JDC == regToValue(params, instructionIndex, jmpInstruction->operands[0].memoryAddress.regDisplacement, &regDisplacementVal))
		{
			return ERROR_JDC;
		}

		jmpTableAddress += regDisplacementVal;

		result->addressSize = jmpInstruction->operands[0].memoryAddress.ptrSize;
		result->jmpTableAddress = jmpTableAddress;
		result->jmpInstructionAddress = jmpInstruction->address;
		result->indirectTableAddress = 0; // not sure if should check for this here too

		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

int32_t findInstructionByAddress(struct DisassembledInstruction* instructions, int32_t numOfInstructions, uint64_t address)
{
	int32_t low = 0;
	int32_t high = numOfInstructions - 1;
	while (low <= high)
	{
		int32_t mid = low + (high - low) / 2;

		if (instructions[mid].address == address) { return mid; }

		if (instructions[mid].address < address) { low = mid + 1; }
		else { high = mid - 1; }
	}

	return -1;
}

int32_t findInstructionByAddressInclusive(struct DisassembledInstruction* instructions, int32_t numOfInstructions, uint64_t address)
{
	int32_t low = 0;
	int32_t high = numOfInstructions - 1;
	while (low <= high)
	{
		int32_t mid = low + (high - low) / 2;

		if (instructions[mid].address <= address && instructions[mid].address + instructions[mid].numOfBytes > address) { return mid; }

		if (instructions[mid].address < address) { low = mid + 1; }
		else { high = mid - 1; }
	}

	return -1;
}

int32_t findInstructionInsertPoint(struct DisassembledInstruction* instructions, int32_t numOfInstructions, uint64_t address)
{
	int32_t low = 0;
	int32_t high = numOfInstructions - 1;
	while (low <= high)
	{
		int32_t mid = low + (high - low) / 2;

		if (instructions[mid].address < address && (mid == high || instructions[mid + 1].address > address)) { return mid + 1; }

		if (instructions[mid].address < address) { low = mid + 1; }
		else { high = mid - 1; }
	}

	return 0;
}

int32_t findAddressInArr(uint64_t* addresses, int32_t numOfAddresses, uint64_t address)
{
	int32_t low = 0;
	int32_t high = numOfAddresses - 1;
	while (low <= high)
	{
		int32_t mid = low + (high - low) / 2;

		if (addresses[mid] == address) { return mid; }

		if (addresses[mid] < address) { low = mid + 1; }
		else { high = mid - 1; }
	}

	return -1;
}

int32_t findJumpTableByAddress(struct JumpTable* jumpTables, int32_t numOfJumpTables, uint64_t address, bool* foundIndirectTable)
{
	int32_t low = 0;
	int32_t high = numOfJumpTables - 1;
	while (low <= high)
	{
		int32_t mid = low + (high - low) / 2;

		if (jumpTables[mid].jmpTableAddress == address)
		{
			if (foundIndirectTable) { *foundIndirectTable = false; }
			return mid;
		}
		else if (jumpTables[mid].indirectTableAddress == address)
		{
			if (foundIndirectTable) { *foundIndirectTable = true; }
			return mid;
		}

		if (jumpTables[mid].jmpTableAddress < address) { low = mid + 1; }
		else { high = mid - 1; }
	}

	return -1;
}

bool checkForAddressInArrInRange(uint64_t* addresses, int32_t numOfAddresses, uint64_t minAddress, uint64_t maxAddress)
{
	int32_t low = 0;
	int32_t high = numOfAddresses - 1;
	while (low <= high)
	{
		int32_t mid = low + (high - low) / 2;

		if (addresses[mid] >= minAddress && addresses[mid] <= maxAddress) { return true; }

		if (addresses[mid] < minAddress) { low = mid + 1; }
		else { high = mid - 1; }
	}

	return false;
}

bool doesInstructionModifyOperand(struct DecompilationParameters* params, int32_t instructionIndex, uint8_t operandNum, bool* overwrites)
{
	if (overwrites != 0)
	{
		*overwrites = false;
	}

	struct DisassembledInstruction* instruction = &params->instructions[instructionIndex];

	if (doesInstructionDoNothing(instruction) ||
		instruction->group1Prefix != NONE_LP) // REPZ instructions are decompiled as void intrinsics and I have not handled the other prefixes yet
	{
		return false;
	}

	enum OpcodeMnemonic opcode = instruction->opcode;

	if (operandNum == 0)
	{
		if ((isOpcodeXor(opcode) || opcode == SBB_X86) && compareOperands(&instruction->operands[0], &instruction->operands[1]))
		{
			if (overwrites != 0) { *overwrites = true; }
			return true;
		}
		else if (isOpcodeOr(opcode) && instruction->operands[1].type == IMMEDIATE_OPERAND)
		{
			if (overwrites != 0) { *overwrites = isImmediateAllOnes(&instruction->operands[1].immediate); }
			return true;
		}
		else if ((isOpcodeAnd(opcode) && instruction->operands[1].type == IMMEDIATE_OPERAND && instruction->operands[1].immediate.value == 0) ||
			(opcode == AND_LC3 && compareOperands(&instruction->operands[0], &instruction->operands[1]) && instruction->operands[2].type == IMMEDIATE_OPERAND && instruction->operands[2].immediate.value == 0))
		{
			if (overwrites != 0) { *overwrites = true; }
			return true;
		}

		if (opcode == IMUL_X86)
		{
			if (instruction->numOfOperands == 3)
			{
				if (overwrites != 0)
				{
					*overwrites = !compareOperands(&instruction->operands[0], &instruction->operands[1]);
				}

				return true;
			}
			else if (instruction->numOfOperands == 2)
			{
				return true;
			}
			else if (instruction->numOfOperands == 1)
			{
				return false;
			}
		}

		if (doesOpcodeOverwriteFirstOperand(opcode) ||
			(opcode >= ADD_LC3 && opcode <= NOT_LC3 && !compareOperands(&instruction->operands[0], &instruction->operands[1])))
		{
			if (overwrites != 0) { *overwrites = true; }
			return true;
		}
		else if (doesOpcodeModifyFirstOperand(opcode))
		{
			return true;
		}
	}
	else if (operandNum == 1)
	{
		if (opcode == XCHG_X86 || isOpcodeST(opcode))
		{
			if (overwrites != 0) { *overwrites = true; }
			return true;
		}
		else if (isOpcodeXor(opcode) || opcode == SBB_X86)
		{
			if (compareOperands(&instruction->operands[0], &instruction->operands[1]))
			{
				if (overwrites != 0) { *overwrites = true; }
				return true;
			}

			return false;
		}
		else if (opcode == AND_LC3 && compareOperands(&instruction->operands[0], &instruction->operands[1]) &&
			instruction->operands[2].type == IMMEDIATE_OPERAND && instruction->operands[2].immediate.value == 0)
		{
			if (overwrites != 0) { *overwrites = true; }
			return true;
		}
	}

	return false;
}

bool doesInstructionAccessRegister(struct DecompilationParameters* params, int32_t instructionIndex, enum Register reg, bool checkUnknownCalls, enum Register* specificReg)
{
	struct DisassembledInstruction* instruction = &params->instructions[instructionIndex];
	enum OpcodeMnemonic opcode = instruction->opcode;

	if (doesInstructionDoNothing(instruction))
	{
		return false;
	}

	if (specificReg) { *specificReg = reg; }

	if (isRegisterStatusFlag(reg))
	{
		switch (opcode)
		{
		case JA_SHORT_X86:
		case JBE_SHORT_X86:
		case CMOVA_X86:
		case CMOVBE_X86:
		case SETA_X86:
		case SETBE_X86:
			return reg == CF_X86_REG || reg == ZF_X86_REG;
		case JB_SHORT_X86:
		case JNB_SHORT_X86:
		case CMOVB_X86:
		case CMOVNB_X86:
		case SETB_X86:
		case SETNB_X86:
		case ADC_X86:
		case SBB_X86:
			return reg == CF_X86_REG;
		case JG_SHORT_X86:
		case JLE_SHORT_X86:
		case CMOVG_X86:
		case CMOVLE_X86:
		case SETG_X86:
		case SETLE_X86:
			return reg == ZF_X86_REG || reg == SF_X86_REG || reg == OF_X86_REG;
		case JGE_SHORT_X86:
		case JL_SHORT_X86:
		case CMOVGE_X86:
		case CMOVL_X86:
		case SETL_X86:
			return reg == SF_X86_REG || reg == OF_X86_REG;
		case JS_SHORT_X86:
		case JNS_SHORT_X86:
		case CMOVS_X86:
		case CMOVNS_X86:
		case SETS_X86:
		case SETNS_X86:
			return reg == SF_X86_REG;
		case JNO_SHORT_X86:
		case JO_SHORT_X86:
		case CMOVNO_X86:
		case CMOVO_X86:
		case SETNO_X86:
		case SETO_X86:
			return reg == OF_X86_REG;
		case JNP_SHORT_X86:
		case JP_SHORT_X86:
		case CMOVNP_X86:
		case CMOVP_X86:
		case SETNP_X86:
		case SETP_X86:
			return reg == PF_X86_REG;
		case JNZ_SHORT_X86:
		case JZ_SHORT_X86:
		case CMOVNZ_X86:
		case CMOVZ_X86:
		case SETNZ_X86:
		case SETZ_X86:
			return reg == ZF_X86_REG;
		}

		return false;
	}
	else if (isRegNZP(reg))
	{
		switch (opcode)
		{
		case BRP_LC3:
			return reg == P_LC3_REG;
		case BRZ_LC3:
			return reg == Z_LC3_REG;
		case BRZP_LC3:
			return reg == Z_LC3_REG || reg == P_LC3_REG;
		case BRN_LC3:
			return reg == N_LC3_REG;
		case BRNP_LC3:
			return reg == N_LC3_REG || reg == P_LC3_REG;
		case BRNZ_LC3:
			return reg == N_LC3_REG || reg == Z_LC3_REG;
		}

		return false;
	}

	struct Function* callee;
	if (checkForKnownFunctionCall(params, instructionIndex, &callee) && callee)
	{
		struct RegisterVariable* regArg = getRegArgByReg(callee, reg);
		if (regArg)
		{
			if (specificReg)
			{
				*specificReg = regArg->reg;
			}

			return true;
		}
	}
	else if (checkUnknownCalls && checkForUnknownFunctionCall(params, instructionIndex))
	{
		int32_t numOfPlatformRegArgs = getNumOfPlatformRegArgs(params->fileFormat);
		const enum Register* platformRegArgs = getPlatformRegArgs(params->fileFormat);
		for (int32_t i = 0; i < numOfPlatformRegArgs; i++)
		{
			if (compareRegisters(reg, platformRegArgs[i]))
			{
				if (specificReg)
				{
					*specificReg = reg;
				}

				return true;
			}
		}
	}

	for (int32_t i = 0; i < instruction->numOfOperands; i++)
	{
		bool overwrites = false;
		struct Operand* op = &(instruction->operands[i]);
		if (op->type == MEMORY_OPERAND)
		{
			if (compareRegisters(op->memoryAddress.reg, reg))
			{
				if (specificReg)
				{
					*specificReg = op->memoryAddress.reg;
				}

				return true;
			}
			else if (compareRegisters(op->memoryAddress.regDisplacement, reg))
			{
				if (specificReg)
				{
					*specificReg = op->memoryAddress.regDisplacement;
				}

				return true;
			}
		}
		else if ((!doesInstructionModifyOperand(params, instructionIndex, i, &overwrites) || !overwrites) && op->type == REGISTER_OPERAND && compareRegisters(op->reg, reg))
		{
			if (specificReg)
			{
				*specificReg = op->reg;
			}

			return true;
		}
	}

	return false;
}

bool doesInstructionModifyRegister(struct DecompilationParameters* params, int32_t instructionIndex, enum Register reg, enum Register* specificReg, bool* overwrites)
{
	if (specificReg) { *specificReg = NO_REG; }
	if (overwrites) { *overwrites = false; }

	struct DisassembledInstruction* instruction = &params->instructions[instructionIndex];
	enum OpcodeMnemonic opcode = instruction->opcode;

	if (doesInstructionDoNothing(instruction))
	{
		return false;
	}

	if (isRegisterStatusFlag(reg))
	{
		if (overwrites) { *overwrites = true; }

		if (isOpcodeCmp(opcode))
		{
			return true;
		}

		switch (opcode)
		{
		case ADD_X86:
		case ADC_X86:
		case SUB_X86:
		case SBB_X86:
		case NEG_X86:
		case CMPXCHG_X86:
			return true;
		case TEST_X86:
		case AND_X86:
		case OR_X86:
		case XOR_X86:
			return reg != AF_X86_REG;
		case BT_X86:
		case BTS_X86:
		case BTR_X86:
			return reg == CF_X86_REG;
		case INC_X86:
		case DEC_X86:
			return reg != CF_X86_REG;
		}

		if (overwrites) { *overwrites = false; }
		return false;
	}
	else if (isRegNZP(reg))
	{
		if (opcode >= ADD_LC3 && opcode <= LDR_LC3)
		{
			if (overwrites) { *overwrites = true; }
			return true;
		}

		return false;
	}

	struct Function* callee = 0;
	if ((checkForKnownFunctionCall(params, instructionIndex, &callee) && callee && compareRegisters(callee->returnReg, reg)) ||
		(checkForUnknownFunctionCall(params, instructionIndex) && compareRegisters(reg, AX_X86_REG)))
	{
		if (overwrites) { *overwrites = true; }
		if (specificReg)
		{
			if (callee) { *specificReg = callee->returnReg; }
			else { *specificReg = params->isa == X86_64_ISA ? RAX_X86_REG : EAX_X86_REG; }
		}

		return true;
	}

	if (compareRegisters(reg, AX_X86_REG)) // some opcodes may modify a register even if it isn't an operand
	{
		if (opcode == CMPXCHG_X86)
		{
			if (specificReg)
			{
				int32_t size = getSizeOfRegister(instruction->operands[1].reg);
				switch (size)
				{
				case 1:
					*specificReg = AL_X86_REG;
					break;
				case 2:
					*specificReg = AX_X86_REG;
					break;
				case 4:
					*specificReg = EAX_X86_REG;
					break;
				case 8:
					*specificReg = RAX_X86_REG;
					break;
				}
			}

			return true;
		}

		if (opcode == IDIV_X86 || opcode == DIV_X86)
		{
			if (specificReg)
			{
				int32_t size = getSizeOfRegister(instruction->operands[0].reg);
				if (instruction->operands[0].type == MEMORY_OPERAND)
				{
					size = instruction->operands[0].memoryAddress.ptrSize;
				}

				switch (size)
				{
				case 1:
					*specificReg = AL_X86_REG;
					break;
				case 2:
					*specificReg = AX_X86_REG;
					break;
				case 4:
					*specificReg = EAX_X86_REG;
					break;
				case 8:
					*specificReg = RAX_X86_REG;
					break;
				}
			}

			return true;
		}

		if ((opcode == IMUL_X86 || opcode == MUL_X86) && instruction->numOfOperands == 1)
		{
			if (specificReg)
			{
				int32_t size = getSizeOfRegister(instruction->operands[0].reg);
				if (instruction->operands[0].type == MEMORY_OPERAND)
				{
					size = instruction->operands[0].memoryAddress.ptrSize;
				}

				switch (size)
				{
				case 1:
				case 2:
					*specificReg = AX_X86_REG;
					break;
				case 4:
					*specificReg = EAX_X86_REG;
					break;
				case 8:
					*specificReg = RAX_X86_REG;
					break;
				}
			}

			return true;
		}
	}
	else if (compareRegisters(reg, DX_X86_REG))
	{
		if ((opcode == IMUL_X86 || opcode == MUL_X86 || opcode == IDIV_X86 || opcode == DIV_X86) && instruction->numOfOperands == 1)
		{
			if (specificReg)
			{
				int32_t size = getSizeOfRegister(instruction->operands[0].reg);
				if (instruction->operands[0].type == MEMORY_OPERAND)
				{
					size = instruction->operands[0].memoryAddress.ptrSize;
				}

				switch (size)
				{
				case 2:
					*specificReg = DX_X86_REG;
					break;
				case 4:
					*specificReg = EDX_X86_REG;
					break;
				case 8:
					*specificReg = RDX_X86_REG;
					break;
				}
			}

			if (overwrites) { *overwrites = true; }
			return true;
		}
	}
	else if (compareRegisters(reg, ST0_X86_REG))
	{
		switch (opcode)
		{
		case FLD_X86:
			if (specificReg) { *specificReg = ST0_X86_REG; }
			if (overwrites) { *overwrites = true; }
			return true;
		}
	}

	for (int32_t i = 0; i < instruction->numOfOperands; i++)
	{
		struct Operand* op = &(instruction->operands[i]);
		if (op->type == REGISTER_OPERAND && compareRegisters(op->reg, reg))
		{
			if (doesInstructionModifyOperand(params, instructionIndex, i, overwrites))
			{
				if (specificReg) { *specificReg = op->reg; }
				return true;
			}
		}
	}

	return false;
}

bool doesInstructionConditionallyModifyRegister(struct DecompilationParameters* params, int32_t instructionIndex, enum Register reg)
{
	struct DisassembledInstruction* instruction = &params->instructions[instructionIndex];
	enum OpcodeMnemonic opcode = instruction->opcode;

	// CMOVcc is not checked here because it is decompiled as a ternary operator, so its dst is always set to something

	if (compareRegisters(reg, AX_X86_REG))
	{
		return opcode == CMPXCHG_X86;
	}

	return false;
}

bool doesInstructionDoNothing(struct DisassembledInstruction* instruction)
{
	if (isOpcodeNOP(instruction->opcode))
	{
		return true;
	}
	else if (isOpcodeMov(instruction->opcode) && compareOperands(&instruction->operands[0], &instruction->operands[1]))
	{
		return true;
	}
	else if (isOpcodeLEA(instruction->opcode) &&
		instruction->operands[0].type == REGISTER_OPERAND && instruction->operands[1].type == MEMORY_OPERAND &&
		compareRegisters(instruction->operands[0].reg, instruction->operands[1].memoryAddress.reg) &&
		instruction->operands[1].memoryAddress.constDisplacement == 0 && instruction->operands[1].memoryAddress.regDisplacement == NO_REG && instruction->operands[1].memoryAddress.scale == 1)
	{
		return true;
	}
	else if ((isOpcodeAdd(instruction->opcode) || isOpcodeSub(instruction->opcode)) && instruction->operands[1].type == IMMEDIATE_OPERAND && instruction->operands[1].immediate.value == 0)
	{
		return true;
	}
	else if ((instruction->opcode == JMP_NEAR_X86 || instruction->opcode == JMP_SHORT_X86) && instruction->operands[0].type == IMMEDIATE_OPERAND && instruction->operands[0].immediate.value == 0)
	{
		return true;
	}

	return false;
}

bool doesInstructionGenerateInterruptOrException(struct DisassembledInstruction* instruction)
{
	switch (instruction->opcode)
	{
	case INT3_X86:
	case INT_X86:
	case HLT_X86:
	case UD0_X86:
	case UD1_X86:
	case UD2_X86:
	case DATA_OPCODE:
		return true;
	}

	return false;
}

bool isImmediateAllOnes(struct Immediate* immediate)
{
	switch (immediate->size)
	{
	case 1:
		return immediate->value == 0xFF;
	case 2:
		return immediate->value == 0xFFFF;
	case 4:
		return immediate->value == 0xFFFFFFFF;
	case 8:
		return immediate->value == 0xFFFFFFFFFFFFFFFF;
	}

	return false;
}

bool compareOperands(struct Operand* op1, struct Operand* op2)
{
	if (op1->type == op2->type)
	{
		struct MemoryAddress* m1 = &op1->memoryAddress;
		struct MemoryAddress* m2 = &op2->memoryAddress;

		switch (op1->type)
		{
		case NO_OPERAND:
			return true;
		case REGISTER_OPERAND:
			return op1->reg == op2->reg;
		case MEMORY_OPERAND:
			return m1->reg == m2->reg && m1->constDisplacement == m2->constDisplacement && m1->ptrSize == m2->ptrSize && m1->scale == m2->scale && m1->constSegment == m2->constSegment && m1->regDisplacement == m2->regDisplacement && m1->regSegment == m2->regSegment;
		case IMMEDIATE_OPERAND:
			return op1->immediate.value == op2->immediate.value;
		}
	}

	return false;
}

uint8_t getSizeOfOperand(struct Operand* operand)
{
	if (operand->type == MEMORY_OPERAND)
	{
		return operand->memoryAddress.ptrSize;
	}
	else if (operand->type == REGISTER_OPERAND)
	{
		return getSizeOfRegister(operand->reg);
	}
	else if (operand->type == IMMEDIATE_OPERAND)
	{
		return operand->immediate.size;
	}

	return 0;
}

bool validateName(struct DecompilationParameters* params, const char* name)
{
	size_t nameLen = strlen(name);
	if (nameLen == 0)
	{
		return false;
	}

	if (name[0] != '_' && (name[0] < 'a' || name[0] > 'z') && (name[0] < 'A' || name[0] > 'Z')) // first character cannot be a number
	{
		return false;
	}

	for (int32_t i = 1; i < nameLen; i++)
	{
		if (name[i] != '_' &&
			(name[i] < 'a' || name[i] > 'z') &&
			(name[i] < 'A' || name[i] > 'Z') &&
			(name[i] < '0' || name[i] > '9'))
		{
			return false;
		}
	}

	for (int32_t i = 0; i < NUM_OF_KEYWORDS; i++)
	{
		if (strcmp(keywordStrs[i], name) == 0)
		{
			return false;
		}
	}

	for (enum PrimitiveType i = VOID_TYPE; i < NUM_OF_PRIMITIVE_TYPES; i++)
	{
		if (strcmp(primitiveTypeToStr(i, false), name) == 0 ||
			strcmp(primitiveTypeToStr(i, true), name) == 0)
		{
			return false;
		}
	}

	for (int32_t i = 0; i < NUM_OF_RETURNING_INTRINSICS; i++)
	{
		if (strcmp(returningIntrinsics[i].name, name) == 0)
		{
			return false;
		}
	}

	for (int32_t i = 0; i < NUM_OF_VOID_INTRINSICS; i++)
	{
		if (strcmp(voidIntrinsics[i].name, name) == 0)
		{
			return false;
		}
	}

	for (int32_t i = 0; i < NUM_OF_CALLING_CONVENTIONS; i++)
	{
		if (strcmp(callingConventionStrs[i], name) == 0)
		{
			return false;
		}
	}

	for (int32_t i = 0; i < params->numOfFunctions; i++)
	{
		if (strcmp(params->functions[i].name.buffer, name) == 0)
		{
			return false;
		}
	}

	for (int32_t i = 0; i < params->numOfImports; i++)
	{
		if (strcmp(params->imports[i].name.buffer, name) == 0)
		{
			return false;
		}
	}

	if (params->currentFunc)
	{
		for (int32_t i = 0; i < params->currentFunc->numOfRegVars; i++)
		{
			if (strcmp(params->currentFunc->regVars[i].name.buffer, name) == 0)
			{
				return false;
			}
		}

		for (int32_t i = 0; i < params->currentFunc->numOfStackVars; i++)
		{
			if (strcmp(params->currentFunc->stackVars[i].name.buffer, name) == 0)
			{
				return false;
			}
		}

		for (int32_t i = 0; i < params->currentFunc->numOfReturnedVars; i++)
		{
			if (strcmp(params->currentFunc->returnedVars[i].name.buffer, name) == 0)
			{
				return false;
			}
		}
	}

	return true;
}

bool checkRegVarScope(struct DecompilationParameters* params, struct RegisterVariable* regVar, int32_t instructionIndex)
{
	// the scope startIndex is when the reg is initialized, so the reg var needs to be decompiled when it is the dst but not as a src
	// the scope endIndex is the last time the reg is accessed before it is initialized again, so as a src it still needs to be the reg var but not as the dst if the instruction also initializes the reg
	bool isRegOverwritten = 0;
	doesInstructionModifyRegister(params, instructionIndex, regVar->reg, 0, &isRegOverwritten);

	for (int32_t i = 0; i < regVar->numOfScopes; i++)
	{
		if (isRegOverwritten)
		{
			if (instructionIndex >= regVar->scopes[i].startIndex && instructionIndex < regVar->scopes[i].endIndex)
			{
				return true;
			}
		}
		else
		{
			if (instructionIndex > regVar->scopes[i].startIndex && instructionIndex <= regVar->scopes[i].endIndex)
			{
				return true;
			}
		}
	}

	return false;
}