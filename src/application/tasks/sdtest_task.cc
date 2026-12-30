#include "sdtest_task.h"

#include "gpio.h"

#include "filesystem_task.h"
#include "sdio_sd.h"


volatile uint8_t TSDTestTask::sdInitState = 0;

TSDTestTask *SDTestTask = nullptr;

//------------------------------------------------------------------------------
TSDTestTask::TSDTestTask() :
		TTask()
{
}

void TSDTestTask::Code()
{
	sem = new TSemaphore(TSemaphore::fstCounting, 4, 0);
	Delay(10);
	SDTestTask->Give();

	extern EventGroupHandle_t startEventGroup;
	xEventGroupSync(startEventGroup, EVENT_BIT_STTASK_STARTED, EVENT_ALL_TASK_STARTED, portMAX_DELAY);

	while(1)
	{
		sem->Take(portMAX_DELAY);
		if(!GPIO_ReadInputDataBit(pinSdDetect.port, pinSdDetect.pin))
		{
			if(sdInitState!=1)
			{
				sdInitState = 2;
				if(SD_Init()!=SD_OK)
				{
					SD_DeInit();
					sdInitState = 0;
					SDTestTask->Give();
				}
				else
				{
					FileSystemTask->SendCommand(TFsBrowser::bcFsMount);
					sdInitState = 1;
				}
			}
		}
		else
		{
			if(sdInitState)
			{
                sdInitState = 0;
#ifdef __MONO_MOD__
                // Let an active read unwind before taking the SDIO driver down.
                FileSystemTask->cardRemoved();
                while (FileSystemTask->namBusy() || FileSystemTask->irWorking()) Delay(1);
#endif
                FileSystemTask->SendCommand(TFsBrowser::bcFsUmount);
                SD_DeInit();
			}
		}
	}
}
