#include "stringRefs.h"
#include "../file-handler/fileHandler.h"

enum JdcStatus getAllStringRefs(struct DecompilationParameters* params)
{
	for (int32_t i = params->currentFunc->firstInstructionIndex; i <= params->currentFunc->lastInstructionIndex; i++)
	{
		struct DisassembledInstruction* instruction = &params->instructions[i];

		uint64_t strAddress = 0;

		for (int32_t j = 0; j < instruction->numOfOperands; j++)
		{
			struct Operand* operand = &instruction->operands[j];
			if (operand->type == IMMEDIATE_OPERAND)
			{
				if (ERROR_JDC == handleNewStringRef(params, operand->immediate.value))
				{
					return ERROR_JDC;
				}
			}
			else if (operand->type == MEMORY_OPERAND && isOpcodeLEA(instruction->opcode))
			{
				uint64_t totalDisplacement = operand->memoryAddress.constDisplacement;

				if (isRegisterInstructionPointer(operand->memoryAddress.reg))
				{
					totalDisplacement += instruction->address + (instruction->numOfBytes / params->addressability);
				}
				else if (operand->memoryAddress.reg != NO_REG || operand->memoryAddress.regDisplacement != NO_REG)
				{
					continue;
				}

				if (ERROR_JDC == handleNewStringRef(params, totalDisplacement))
				{
					return ERROR_JDC;
				}
			}
		}
	}

	return SUCCESS_JDC;
}

bool checkForStringRef(struct DecompilationParameters* params, uint64_t address, struct StringRef** stringRefRef)
{
	for (int32_t i = 0; i < params->currentFunc->numOfStringRefs; i++)
	{
		if (address == params->currentFunc->stringRefs[i].stringAddress)
		{
			if (stringRefRef) { *stringRefRef = &params->currentFunc->stringRefs[i]; }
			return true;
		}
	}

	return false;
}

static enum JdcStatus handleNewStringRef(struct DecompilationParameters* params, uint64_t address)
{
	if (checkForStringRef(params, address, 0) || address < params->imageBase)
	{
		return SUCCESS_JDC;
	}

	struct FileSection* section = 0;
	uint64_t fileOffset = rvaToFileOffset(params->sections, params->numOfSections, params->addressability, address - params->imageBase, &section);

	if (fileOffset == 0 || fileOffset >= params->numOfFileBytes || !section || section->type != INIT_DATA_FST || !section->isReadOnly)
	{
		return SUCCESS_JDC;;
	}

	bool isString = true;

	struct JdcStr strBuffer = initializeJdcStr();
	int32_t len = 0;
	char byte = 0;
	while (1)
	{
		byte = *(char*)(params->fileBytes + len + fileOffset);

		if (byte == 0)
		{
			break;
		}
		else if (len > 1000 || (byte < ' ' && (byte < '\a' || byte > '\r')) || byte > '~') // checking if len isn't too long, and the byte is either an escape char or a character
		{
			isString = false;
			break;
		}

		char c[2] = { byte, 0 }; // so the byte is null terminated
		switch (byte)
		{
		case '\a':
			strcatJdc(&strBuffer, "\\n");
			break;
		case '\b':
			strcatJdc(&strBuffer, "\\b");
			break;
		case '\f':
			strcatJdc(&strBuffer, "\\f");
			break;
		case '\n':
			strcatJdc(&strBuffer, "\\n");
			break;
		case '\r':
			strcatJdc(&strBuffer, "\\r");
			break;
		case '\t':
			strcatJdc(&strBuffer, "\\t");
			break;
		case '\v':
			strcatJdc(&strBuffer, "\\");
			break;
		default:
			strcatJdc(&strBuffer, c);
			break;
		}

		len++;
	}

	if (isString && len > 0)
	{
		struct StringRef* newStringRefs = (struct StringRef*)realloc(params->currentFunc->stringRefs, sizeof(struct StringRef) * (params->currentFunc->numOfStringRefs + 1));
		if (!newStringRefs)
		{
			return ERROR_JDC;
		}

		params->currentFunc->stringRefs = newStringRefs;
		struct StringRef* stringRef = &params->currentFunc->stringRefs[params->currentFunc->numOfStringRefs];
		params->currentFunc->numOfStringRefs++;

		stringRef->stringAddress = address;
		stringRef->strLen = len;

		stringRef->bufferName = initializeJdcStr();
		sprintfJdc(&stringRef->bufferName, false, "strRef%d", params->currentFunc->numOfStringRefs);

		stringRef->str = initializeJdcStrWithVal(strBuffer.buffer);
	}

	return freeJdcStr(&strBuffer);
}