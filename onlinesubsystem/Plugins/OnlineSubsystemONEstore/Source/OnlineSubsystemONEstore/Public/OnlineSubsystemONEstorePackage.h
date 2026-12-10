// Copyright One store Co., Ltd.

// Intentionally no #pragma once: this header toggles PACKAGE_SCOPE per including module,
// following the pattern used by the engine's own online subsystems.

#include "CoreMinimal.h"

/** Members marked PACKAGE_SCOPE are public inside this module and protected to everyone else. */
#undef PACKAGE_SCOPE
#ifdef ONLINESUBSYSTEMONESTORE_PACKAGE
#define PACKAGE_SCOPE public
#else
#define PACKAGE_SCOPE protected
#endif
