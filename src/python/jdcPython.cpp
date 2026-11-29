#include <pybind11/pybind11.h>
#include "../decompiler/decompilationStructs.h"
#include "../decompiler/functions.h"

PYBIND11_MODULE(jdc, m) {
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

	//m.def("decompile_function", &decompileFunction, "Decompile function");
}