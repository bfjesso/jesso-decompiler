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
		.def_readonly("fileBytes", &MainGui::fileBytes)
		.def_readonly("numOfFileBytes", &MainGui::numOfFileBytes)
		.def_readonly("sections", &MainGui::sections)
		.def_readonly("numOfSections", &MainGui::numOfSections)
		.def_readonly("imports", &MainGui::imports)
		.def_readonly("numOfImports", &MainGui::numOfImports)
		.def_readonly("libraryNames", &MainGui::libraryNames)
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
		.def_readwrite("name", &ImportedFunction::name)
		.def_readwrite("address", &ImportedFunction::address)
		.def_readwrite("libraryNameIndex", &ImportedFunction::libraryNameIndex);

	pybind11::class_<DisassembledInstruction>(m, "DisassembledInstruction")
		.def_readwrite("group1Prefix", &DisassembledInstruction::group1Prefix)
		.def_readwrite("opcode", &DisassembledInstruction::opcode)
		.def_readwrite("operands", &DisassembledInstruction::operands)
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

	pybind11::class_<Condition>(m, "Condition")
		.def_readwrite("jccIndex", &Condition::jccIndex)
		.def_readwrite("dstIndex", &Condition::dstIndex)
		.def_readwrite("exitIndex", &Condition::exitIndex)
		.def_readwrite("firstBodyIndex", &Condition::firstBodyIndex)
		.def_readwrite("lastBodyIndex", &Condition::lastBodyIndex)
		.def_readwrite("conditionType", &Condition::conditionType)
		.def_readwrite("combinedJccIndexes", &Condition::combinedJccIndexes)
		.def_readwrite("numOfCombinedJccs", &Condition::numOfCombinedJccs)
		.def_readwrite("combinedJccsLogicType", &Condition::combinedJccsLogicType)
		.def_readwrite("connectedUpperConditionIndex", &Condition::connectedUpperConditionIndex)
		.def_readwrite("connectedLowerConditionIndex", &Condition::connectedLowerConditionIndex)
		.def_readwrite("indentLevel", &Condition::indentLevel);

	pybind11::class_<Function>(m, "Function")
		.def_readwrite("returnType", &Function::returnType)
		.def_readwrite("returnReg", &Function::returnReg)
		.def_readwrite("callingConvention", &Function::callingConvention)
		.def_readwrite("name", &Function::name)
		.def_readwrite("stackVars", &Function::stackVars)
		.def_readwrite("returnedVars", &Function::returnedVars)
		.def_readwrite("regVars", &Function::regVars)
		.def_readwrite("numOfStackVars", &Function::numOfStackVars)
		.def_readwrite("numOfReturnedVars", &Function::numOfReturnedVars)
		.def_readwrite("numOfRegVars", &Function::numOfRegVars)
		.def_readwrite("hasDoneInitialAnalysis", &Function::hasDoneInitialAnalysis)
		.def_readwrite("firstInstructionIndex", &Function::firstInstructionIndex)
		.def_readwrite("lastInstructionIndex", &Function::lastInstructionIndex)
		.def_readwrite("conditions", &Function::conditions)
		.def_readwrite("numOfConditions", &Function::numOfConditions)
		.def_readwrite("associatedInstructions", &Function::associatedInstructions)
		.def_readwrite("numOfLines", &Function::numOfLines)
		.def_readwrite("associatedInstructionsBufferLen", &Function::associatedInstructionsBufferLen);

	m.def("set_main_gui", &SetPythonMainGui);
	m.def("get_main_gui", &GetPythonMainGui, pybind11::return_value_policy::reference);

	//m.def("decompile_function", &decompileFunction, "Decompile function");
}