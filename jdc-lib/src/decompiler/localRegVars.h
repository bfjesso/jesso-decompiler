#pragma once
#include "decompilationUtils.h"

enum JdcStatus getAllLocalRegVars(struct DecompilationParameters* params);

static enum JdcStatus getLocalRegVarsFromConditionalInstructions(struct DecompilationParameters* params);

static enum JdcStatus getLocalRegVarsFromConditions(struct DecompilationParameters* params);

static enum JdcStatus getTempLocalRegVars(struct DecompilationParameters* params);

static enum JdcStatus addLocalRegVarScopesFromCondition(struct DecompilationParameters* params, struct Condition* condition, struct RegisterVariable* regVar);

static enum JdcStatus addLocalRegVarScopesUpward(struct DecompilationParameters* params, int32_t startInstructionIndex, struct RegisterVariable* regVar);

static enum JdcStatus addLocalRegVarScopesDownward(struct DecompilationParameters* params, int32_t startInstructionIndex, struct RegisterVariable* regVar);

bool isRegisterAccessedBeforeInit(struct DecompilationParameters* params, int32_t startInstructionIndex, int32_t lastInstructionIndex, enum Register reg, bool ignoreInitialization, int32_t callNum);