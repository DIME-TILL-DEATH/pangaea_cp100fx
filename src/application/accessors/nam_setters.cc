#ifdef __MONO_MOD__
#include "nam_setters.h"
#include "filesystem_task.h"
#include "sharc_task.h"

// Runtime NAM state belongs to the DSP session. Do not copy it into a
// legacy preset or issue SPI from UI. No new Console command at this stage.
void nam_on_setter(uint32_t value)
{
    if (value > 1u || FileSystemTask->namBusy() || !SharcTask->namLoaded()) return;
    SharcTask->setParameter(WIRE_NAM, NAM_ENABLE, uint8_t(value));
}
#endif
