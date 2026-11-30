#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include "../decompiler/decompilationStructs.h"
#include "../decompiler/functions.h"
#include "../gui/mainGui.h"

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
	pybind11::class_<Condition>(m, "Condition")
		.def_readwrite("jccIndex", &Condition::jccIndex)
		.def_readwrite("dstIndex", &Condition::dstIndex)
		.def_readwrite("conditionType", &Condition::conditionType);

	pybind11::class_<Function>(m, "Function")
		.def_readwrite("name", &Function::name)
		.def_readwrite("conditions", &Function::conditions)
		.def_readwrite("numOfConditions", &Function::numOfConditions);

	pybind11::class_<DecompilationParameters>(m, "DecompilationParameters")
		.def_readwrite("functions", &DecompilationParameters::functions)
		.def_readwrite("currentFunc", &DecompilationParameters::currentFunc);

	pybind11::class_<MainGui>(m, "MainGui")
		.def_readonly("functions", &MainGui::functions)
		.def_readonly("decompParams", &MainGui::decompParams)
		.def_readonly("disassembledInstructions", &MainGui::disassembledInstructions)
		.def_readonly("fileFormat", &MainGui::fileFormat)
		.def_readonly("isa", &MainGui::isa)
		.def_readonly("imageBase", &MainGui::imageBase);

	m.def("set_main_gui", &SetPythonMainGui);
	m.def("get_main_gui", &GetPythonMainGui, pybind11::return_value_policy::reference);

	//m.def("decompile_function", &decompileFunction, "Decompile function");
}