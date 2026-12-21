#pragma once
#include "decompilationStructs.h"

enum JdcStatus getAllStringRefs(struct DecompilationParameters* params);

bool checkForStringRef(struct DecompilationParameters* params, uint64_t address, struct StringRef** stringRefRef);

static enum JdcStatus handleNewStringRef(struct DecompilationParameters* params, uint64_t address);