#ifndef SD_TEST_H_
#define SD_TEST_H_

#include "appdefs.h"

class TSDTestTask: public TTask
{
public:
	TSDTestTask();

	inline void Give()
	{
		if (!sem) return;
		if(cortex_isr_num())
		{
			BaseType_t HigherPriorityTaskWoken = pdFALSE;
			sem->GiveFromISR(&HigherPriorityTaskWoken);
			if(HigherPriorityTaskWoken)
				TScheduler::Yeld();
		}
		else
			sem->Give();
	}

	static volatile uint8_t sdInitState;

private:
	void Code() override;
	TSemaphore *sem{nullptr};
};

extern TSDTestTask *SDTestTask;

#endif /* SD_TEST_H_ */
