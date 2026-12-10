// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"

/**
 * Subsystem name. FName comparison is case-insensitive, so ini files may spell it "ONEstore".
 * Defined here rather than in the engine's OnlineSubsystemNames.h (which we cannot edit).
 */
#ifndef ONESTORE_SUBSYSTEM
#define ONESTORE_SUBSYSTEM FName(TEXT("ONESTORE"))
#endif
