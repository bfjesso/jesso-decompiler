#pragma once
#include "../jdc-str/jdcStr.h"
#include "../disassembler/disassemblyStructs.h"

#define NUM_OF_PRIMITIVE_TYPES 15

enum PrimitiveType
{
	VOID_TYPE,

	INT8_TYPE,
	UINT8_TYPE,

	INT16_TYPE,
	UINT16_TYPE,

	INT32_TYPE,
	UINT32_TYPE,

	INT64_TYPE,
	UINT64_TYPE,

	INT128_TYPE,
	INT256_TYPE,
	INT512_TYPE,

	FLOAT_TYPE,
	DOUBLE_TYPE,
	LONG_DOUBLE_TYPE,
};

struct DataType
{
	uint8_t pointerLevel;
	uint16_t arrayLen;
	enum PrimitiveType primitiveType;
};

#ifdef __cplusplus
extern "C"
{
#endif

	const char* primitiveTypeToStr(enum PrimitiveType primitive, bool useStdInt);

	void dataTypeToStr(struct DataType dataType, bool useStdInt, struct JdcStr* result);

#ifdef __cplusplus
}
#endif

bool isPrimitiveInteger(enum PrimitiveType primitive);

bool isPrimitiveUnsigned(enum PrimitiveType primitive);

enum PrimitiveType getIntType(uint8_t size, bool isSigned);

enum PrimitiveType getAddressPrimitive(enum InstructionSetArchitecture isa);

bool isDataTypePtr(struct DataType dataType);

bool doDataTypesRequireCasting(struct DataType t1, struct DataType t2, enum InstructionSetArchitecture isa);

uint8_t getDataTypeSize(struct DataType dataType, enum InstructionSetArchitecture isa);

uint8_t getPrimitiveTypeSize(enum PrimitiveType primitiveType);

enum JdcStatus getRegisterDataType(struct DisassembledInstruction* instruction, uint8_t operandNum, enum Register reg, struct DataType* result);

enum JdcStatus getMemoryAddressDataType(struct DisassembledInstruction* instruction, struct MemoryAddress* memAddress, struct DataType* result);

enum JdcStatus getOperandDataType(struct DisassembledInstruction* instruction, struct Operand* operand, struct DataType* result);
