#pragma once
#include "decompilationStructs.h"

#ifdef __cplusplus
extern "C"
{
#endif

	enum JdcStatus setArgsOfCalledImports(struct DecompilationParameters* params, struct Function* func);

#ifdef __cplusplus
}
#endif
