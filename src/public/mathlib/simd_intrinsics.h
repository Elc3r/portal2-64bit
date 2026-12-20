#pragma once

#if defined( __aarch64__ )
// Share the vendored SSE implementation with the native VPC host tool.
#define SSE2NEON_PRECISE_MINMAX 1
#define SSE2NEON_PRECISE_DIV 1
#define SSE2NEON_PRECISE_SQRT 1
#include "../../external/vpc/common/sse2neon.h"
#else
#include <xmmintrin.h>
#endif
