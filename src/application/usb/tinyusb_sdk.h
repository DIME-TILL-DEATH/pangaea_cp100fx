#pragma once

// SDK imports kgp_sdk_libc overloads into C++ name lookup. TinyUSB's
// C-compatible inline helpers must select one implementation explicitly.
#include "appdefs.h"

#define TU_CP_LIBC(name) ::kgp_sdk_libc::name
#include "tusb.h"
