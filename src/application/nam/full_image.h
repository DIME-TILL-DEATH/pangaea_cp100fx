#pragma once
#include "../dsp_control/nam_transfer.h"
#include "../json/reader.h"

namespace Nam {
// FileSystemTask only. Never creates a temporary file or caches a model.
Result uploadFull(Json::Input& input, Link& link, uint16_t id, Progress& progress);
}
