#ifdef __MONO_MOD__
#include "nam_setters.h"
#include "filesystem_task.h"
#include "sharc_task.h"
#include "slot_parameters.h"

// Runtime NAM state belongs to the DSP session. Do not copy it into a
// legacy preset or issue SPI from UI. No new Console command at this stage.
void nam_on_setter(uint32_t value)
{
    if (value > 1u || FileSystemTask->namBusy() || !SharcTask->namLoaded()) return;
    SlotParameters::set({SLOT_NAM,TYPE_NAM_A2FULL,SLOT_ENABLE},uint16_t(value));
}
#endif
