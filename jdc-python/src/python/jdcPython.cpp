#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "decompiler/decompilationStructs.h"
#include "decompiler/functions.h"
#include "gui/mainGui.h"

static MainGui* mainGuiPy = nullptr;

void SetPythonMainGui(pybind11::object capsuleObj)
{
	mainGuiPy = (MainGui*)(PyCapsule_GetPointer(capsuleObj.ptr(), "MainGui*"));
}

MainGui* GetPythonMainGui()
{
	return mainGuiPy;
}

PYBIND11_MODULE(jdc, m)
{
	pybind11::class_<MainGui>(m, "MainGui")
		.def_readonly("fileFormat", &MainGui::fileFormat)
		.def_readonly("isa", &MainGui::isa)
		.def_readonly("imageBase", &MainGui::imageBase)
		.def_readonly("entryPoint", &MainGui::entryPoint)
		.def_readonly("addressability", &MainGui::addressability)
		.def_property_readonly("fileBytes", [](const MainGui& mainGui) {
		return std::vector<uint8_t>(mainGui.fileBytes, mainGui.fileBytes + mainGui.numOfFileBytes);
			}
		)
		.def_readonly("numOfFileBytes", &MainGui::numOfFileBytes)
		.def_property_readonly("sections", [](const MainGui& mainGui) {
		return std::vector<FileSection>(mainGui.sections, mainGui.sections + mainGui.numOfSections);
			}
		)
		.def_readonly("numOfSections", &MainGui::numOfSections)
		.def_property_readonly("sections", [](const MainGui& mainGui) {
		return std::vector<ImportedFunction>(mainGui.imports, mainGui.imports + mainGui.numOfImports);
			}
		)
		.def_readonly("numOfImports", &MainGui::numOfImports)
		.def_property_readonly("libraryNames", [](const MainGui& mainGui) {
		return std::vector<JdcStr>(mainGui.libraryNames, mainGui.libraryNames + mainGui.numOfLibraries);
			}
		)
		.def_readonly("numOfLibraries", &MainGui::numOfLibraries)
		.def_readonly("disassembledInstructions", &MainGui::disassembledInstructions)
		.def_readonly("jumpTables", &MainGui::jumpTables)
		.def_readonly("functions", &MainGui::functions);

	pybind11::class_<JdcStr>(m, "JdcStr")
		.def_readwrite("buffer", &JdcStr::buffer)
		.def_readwrite("bufferSize", &JdcStr::bufferSize);

	pybind11::enum_<InstructionSetArchitecture>(m, "InstructionSetArchitecture")
		.value("X86_ISA", InstructionSetArchitecture::X86_ISA)
		.value("X86_64_ISA", InstructionSetArchitecture::X86_64_ISA)
		.value("LC3_ISA", InstructionSetArchitecture::LC3_ISA);

	pybind11::enum_<FileFormat>(m, "FileFormat")
		.value("UNKNOWN_FF", FileFormat::UNKNOWN_FF)
		.value("PE_FF", FileFormat::PE_FF)
		.value("ELF_FF", FileFormat::ELF_FF);

	pybind11::enum_<FileSectionType>(m, "FileSectionType")
		.value("OTHER_FST", FileSectionType::OTHER_FST)
		.value("CODE_FST", FileSectionType::CODE_FST)
		.value("INIT_DATA_FST", FileSectionType::INIT_DATA_FST)
		.value("UNINIT_DATA_FST", FileSectionType::UNINIT_DATA_FST);

	pybind11::class_<FileSection>(m, "FileSection")
		.def_readwrite("name", &FileSection::name)
		.def_readwrite("type", &FileSection::type)
		.def_readwrite("isReadOnly", &FileSection::isReadOnly)
		.def_readwrite("rva", &FileSection::rva)
		.def_readwrite("fileOffset", &FileSection::fileOffset)
		.def_readwrite("physicalSize", &FileSection::physicalSize);

	pybind11::class_<ImportedFunction>(m, "ImportedFunction")
		.def_readwrite("function", &ImportedFunction::function)
		.def_readwrite("address", &ImportedFunction::address)
		.def_readwrite("libraryNameIndex", &ImportedFunction::libraryNameIndex);

	pybind11::enum_<OperandType>(m, "OperandType")
		.value("NO_OPERAND", OperandType::NO_OPERAND)
		.value("REGISTER_OPERAND", OperandType::REGISTER_OPERAND)
		.value("MEMORY_OPERAND", OperandType::MEMORY_OPERAND)
		.value("IMMEDIATE_OPERAND", OperandType::IMMEDIATE_OPERAND);

	pybind11::class_<MemoryAddress>(m, "MemoryAddress")
		.def_readwrite("constDisplacement", &MemoryAddress::constDisplacement)
		.def_readwrite("regSegment", &MemoryAddress::regSegment)
		.def_readwrite("reg", &MemoryAddress::reg)
		.def_readwrite("regDisplacement", &MemoryAddress::regDisplacement)
		.def_readwrite("constSegment", &MemoryAddress::constSegment)
		.def_readwrite("ptrSize", &MemoryAddress::ptrSize)
		.def_readwrite("scale", &MemoryAddress::scale);

	pybind11::class_<Immediate>(m, "Immediate")
		.def_readwrite("value", &Immediate::value)
		.def_readwrite("size", &Immediate::size);

	pybind11::class_<Operand>(m, "Operand")
		.def_readwrite("reg", &Operand::reg)
		.def_readwrite("memoryAddress", &Operand::memoryAddress)
		.def_readwrite("immediate", &Operand::immediate)
		.def_readwrite("type", &Operand::type);

	pybind11::class_<DisassembledInstruction>(m, "DisassembledInstruction")
		.def_readwrite("group1Prefix", &DisassembledInstruction::group1Prefix)
		.def_readwrite("opcode", &DisassembledInstruction::opcode)
		.def_property_readonly("operands", [](const DisassembledInstruction& instruction) {
		return std::vector<Operand>(instruction.operands, instruction.operands + instruction.numOfOperands);
			}
		)
		.def_readwrite("opmask", &DisassembledInstruction::opmask)
		.def_readwrite("zeroMasking", &DisassembledInstruction::zeroMasking)
		.def_readwrite("numOfOperands", &DisassembledInstruction::numOfOperands)
		.def_readwrite("operandSizeAttribute", &DisassembledInstruction::operandSizeAttribute)
		.def_readwrite("numOfBytes", &DisassembledInstruction::numOfBytes)
		.def_readwrite("isCalled", &DisassembledInstruction::isCalled)
		.def_readwrite("isJmpDst", &DisassembledInstruction::isJmpDst)
		.def_readwrite("address", &DisassembledInstruction::address);

	pybind11::class_<JumpTable>(m, "JumpTable")
		.def_readwrite("jmpTableAddress", &JumpTable::jmpTableAddress)
		.def_readwrite("indirectTableAddress", &JumpTable::indirectTableAddress)
		.def_readwrite("jmpInstructionAddress", &JumpTable::jmpInstructionAddress)
		.def_readwrite("addressSize", &JumpTable::addressSize);

	pybind11::class_<DataType>(m, "DataType")
		.def_readwrite("pointerLevel", &DataType::pointerLevel)
		.def_readwrite("arrayLen", &DataType::arrayLen)
		.def_readwrite("primitiveType", &DataType::primitiveType);

	pybind11::class_<StackVariable>(m, "StackVariable")
		.def_readwrite("dataType", &StackVariable::dataType)
		.def_readwrite("isArgument", &StackVariable::isArgument)
		.def_readwrite("offsetFromInitSP", &StackVariable::offsetFromInitSP)
		.def_readwrite("name", &StackVariable::name);

	pybind11::class_<ReturnedVariable>(m, "ReturnedVariable")
		.def_readwrite("dataType", &ReturnedVariable::dataType)
		.def_readwrite("calleeAddress", &ReturnedVariable::calleeAddress)
		.def_readwrite("callInstructionAddress", &ReturnedVariable::callInstructionAddress)
		.def_readwrite("returnReg", &ReturnedVariable::returnReg)
		.def_readwrite("name", &ReturnedVariable::name);

	pybind11::class_<RegVarScope>(m, "RegVarScope")
		.def_readwrite("instructionIndex", &RegVarScope::instructionIndex)
		.def_readwrite("type", &RegVarScope::type);

	pybind11::class_<RegisterVariable>(m, "RegisterVariable")
		.def_readwrite("dataType", &RegisterVariable::dataType)
		.def_readwrite("reg", &RegisterVariable::reg)
		.def_readwrite("isArgument", &RegisterVariable::isArgument)
		.def_readwrite("numOfScopes", &RegisterVariable::numOfScopes)
		.def_property_readonly("scopes", [](const RegisterVariable& regVar) {
		return std::vector<RegVarScope>(regVar.scopes, regVar.scopes + regVar.numOfScopes);
			}
		)
		.def_readwrite("name", &RegisterVariable::name);

	pybind11::class_<Condition>(m, "Condition")
		.def_readwrite("jccIndex", &Condition::jccIndex)
		.def_readwrite("dstIndex", &Condition::dstIndex)
		.def_readwrite("exitIndex", &Condition::exitIndex)
		.def_readwrite("firstBodyIndex", &Condition::firstBodyIndex)
		.def_readwrite("lastBodyIndex", &Condition::lastBodyIndex)
		.def_readwrite("conditionType", &Condition::conditionType)
		.def_property_readonly("combinedJccIndexes", [](const Condition& condition) {
		return std::vector<int32_t>(condition.combinedJccIndexes, condition.combinedJccIndexes + condition.numOfCombinedJccs);
			}
		)
		.def_readwrite("numOfCombinedJccs", &Condition::numOfCombinedJccs)
		.def_readwrite("combinedJccsLogicType", &Condition::combinedJccsLogicType)
		.def_readwrite("connectedUpperConditionIndex", &Condition::connectedUpperConditionIndex)
		.def_readwrite("connectedLowerConditionIndex", &Condition::connectedLowerConditionIndex)
		.def_readwrite("indentLevel", &Condition::indentLevel);

	pybind11::class_<AssociatedInstructions>(m, "AssociatedInstructions")
		.def_property_readonly("indexes", [](const AssociatedInstructions& ai) {
		return std::vector<RegVarScope>(ai.indexes, ai.indexes + ai.numOfIndexes);
			}
		)
		.def_readwrite("numOfIndexes", &AssociatedInstructions::numOfIndexes);

	pybind11::class_<Function>(m, "Function")
		.def_readwrite("returnType", &Function::returnType)
		.def_readwrite("returnReg", &Function::returnReg)
		.def_readwrite("callingConvention", &Function::callingConvention)
		.def_readwrite("name", &Function::name)
		.def_property_readonly("stackVars", [](const Function& function) {
		return std::vector<StackVariable>(function.stackVars, function.stackVars + function.numOfStackVars);
			}
		)
		.def_property_readonly("returnedVars", [](const Function& function) {
		return std::vector<ReturnedVariable>(function.returnedVars, function.returnedVars + function.numOfReturnedVars);
			}
		)
		.def_property_readonly("regVars", [](const Function& function) {
		return std::vector<RegisterVariable>(function.regVars, function.regVars + function.numOfRegVars);
			}
		)
		.def_readwrite("numOfStackVars", &Function::numOfStackVars)
		.def_readwrite("numOfReturnedVars", &Function::numOfReturnedVars)
		.def_readwrite("numOfRegVars", &Function::numOfRegVars)
		.def_readwrite("hasDoneInitialAnalysis", &Function::hasDoneInitialAnalysis)
		.def_readwrite("firstInstructionIndex", &Function::firstInstructionIndex)
		.def_readwrite("lastInstructionIndex", &Function::lastInstructionIndex)
		.def_property_readonly("conditions", [](const Function& function) {
		return std::vector<Condition>(function.conditions, function.conditions + function.numOfConditions);
			}
		)
		.def_readwrite("numOfConditions", &Function::numOfConditions)
		.def_property_readonly("associatedInstructions", [](const Function& function) {
		return std::vector<AssociatedInstructions>(function.associatedInstructions, function.associatedInstructions + function.numOfLines);
			}
		)
		.def_readwrite("numOfLines", &Function::numOfLines)
		.def_readwrite("associatedInstructionsBufferLen", &Function::associatedInstructionsBufferLen);

	m.def("set_main_gui", &SetPythonMainGui);
	m.def("get_main_gui", &GetPythonMainGui, pybind11::return_value_policy::reference);

	//m.def("decompile_function", &decompileFunction, "Decompile function");
}