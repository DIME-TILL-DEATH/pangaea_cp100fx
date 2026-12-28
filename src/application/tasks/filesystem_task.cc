#include "filesystem_task.h"

#include "format.h"

#include "display_task.h"
#include "ui_task.h"
#ifdef __MONO_MOD__
#include "sharc_task.h"
#include "sdtest_task.h"
#endif


TFileSystemTask *FileSystemTask = nullptr;
TFsBrowser *fileBrowser = nullptr;
//------------------------------------------------------------------------------
TFileSystemTask::TFileSystemTask() :
		TTask()
{
	queue = new TQueue(4, sizeof(TFsBrowser::browse_command_t));
	responseQueue = new TQueue(4, sizeof(TResponse));
}

TFileSystemTask::~TFileSystemTask()
{
	delete queue;
	delete responseQueue;
}

//-----------------------------------------------------------------------------------------------------
void TFileSystemTask::Code()
{
	TFsBrowser::browse_command_t browse_command;
	fileBrowser = new TFsBrowser();

	extern EventGroupHandle_t startEventGroup;
	xEventGroupSync(startEventGroup, EVENT_BIT_FSTASK_STARTED, EVENT_ALL_TASK_STARTED, portMAX_DELAY);

	while(1)
	{
		queue->Receive((void*)&browse_command, portMAX_DELAY);

#ifdef __MONO_MOD__
        if (browse_command == TFsBrowser::bcNam) {
            if (TSDTestTask::sdInitState == 1) library.perform(namAction, *SharcTask);
            else library.unmount();
            namPending = false;
            UITask->refreshMenu();
            continue;
        }
        if (browse_command == TFsBrowser::bcFsUmount) {
            library.unmount();
            UITask->refreshMenu();
        }
#endif
        fileBrowser->Browse(browse_command, object);
#ifdef __MONO_MOD__
        if (browse_command == TFsBrowser::bcFsMount) library.mounted();
#endif
	}
}
//------------------------------------------------------------------------------
void TFileSystemTask::SendCommand(TFsBrowser::browse_command_t browse_command)
{
	TFsBrowser::browse_command_t tmp = browse_command;
	queue->SendToBack((void*)&tmp, portMAX_DELAY);
}

void TFileSystemTask::SendCommandFromISR(TFsBrowser::browse_command_t browse_command, BaseType_t *HigherPriorityTaskWoken)
{
	TFsBrowser::browse_command_t tmp = browse_command;
	queue->SendToBackFromISR((void*)&tmp, HigherPriorityTaskWoken);
}

void TFileSystemTask::SendResponse(const TResponse &response)
{
	responseQueue->SendToBack((void*)&response, portMAX_DELAY);
}

TFileSystemTask::TResponse TFileSystemTask::GetResponseBlocking()
{
	TResponse response;
	responseQueue->Receive((void*)&response, portMAX_DELAY);
	return response;
}

#ifdef __MONO_MOD__
// One UI request at a time. Never hold a reference to a menu while loading.
void TFileSystemTask::requestNam(Nam::Action action)
{
    if (namPending) return;
    namAction = action;
    namPending = true;
    auto command = TFsBrowser::bcNam;
    if (queue->SendToBack(&command, 0) != TQueue::qsrPass)
        namPending = false;
}
#endif
