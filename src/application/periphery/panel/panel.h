#pragma once
#include "../../input/user_input.h"

namespace Panel {
void init();
UserInput::TUserInputState readState();
bool readStep(TEncStep& step);
void encoderIrq();
}
