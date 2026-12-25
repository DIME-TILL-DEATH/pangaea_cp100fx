#pragma once
#include "appdefs.h"
#include "../input/events.h"

class TIOTask : public TTask {
    void Code() override;
};

extern TIOTask *IOTask;
