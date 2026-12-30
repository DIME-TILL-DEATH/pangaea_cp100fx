#include "filesystem_task.h"

#include "format.h"

#include "display_task.h"
#include "ui_task.h"
#ifdef __MONO_MOD__
#include "sharc_task.h"
#include "sdtest_task.h"
#include "../dsp_control/ir_transfer.h"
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
		if (browse_command == TFsBrowser::bcIrUi)
		{
			// Browse() retains the old response API. Capture only this panel
			// operation's result; never send it to the Console response queue.
			irView = IrView{};
			irDispatch = true;
			if (irAction == TFsBrowser::bcRestoreImp || TSDTestTask::sdInitState == 1)
			{
				fileBrowser->Browse(irAction, object);
			}
			else
			{
				object = fs_object_t{};
				object.type = fotUnknown;
			}
			irDispatch = false;

			irView.type = object.type;
			const auto position = fileBrowser->FilePosition();
			irView.fileIndex = object.type == fotFile ? position.index : 0;
			irView.fileCount = position.total;

			if (object.type == fotFile) irView.format = fileBrowser->LastIrFormat();

			// Keep the complete FAT long name. The existing display code,
			// not the filesystem worker, decides how to present it.
			auto copyLabel = [](char* dest, unsigned capacity, const emb_string& value)
			{
				const unsigned n = value.length() < capacity - 1 ? value.length() : capacity - 1;
				kgp_sdk_libc::memcpy(dest, value.c_str(), n);
				dest[n] = 0;
			};
			if (object.type != fotUnknown)
				copyLabel(irView.directory, sizeof irView.directory, fileBrowser->CurrDir(false));
			copyLabel(irView.name, sizeof irView.name, object.name);

			taskENTER_CRITICAL();
			irPending = false;
			irReady = !irAbandoned;
			taskEXIT_CRITICAL();

			UITask->refreshMenu();
			continue;
		}
		if (browse_command == TFsBrowser::bcNam)
		{
			if (TSDTestTask::sdInitState == 1) library.perform(namAction, *SharcTask);
			else library.unmount();
			namPending = false;
			UITask->refreshMenu();
			continue;
		}
		if (browse_command == TFsBrowser::bcFsUmount)
		{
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
#ifdef __MONO_MOD__
	if (irDispatch)
	{
		irView.response = response.responseType;
		if (response.responseType == rpIrDspError && Ir::lastStatusValid)
			irView.dspError = Ir::lastDspError;
		return;
	}
#endif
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
	if (namPending || irBusy()) return;

	namAction = action;
	namPending = true;

	auto command = TFsBrowser::bcNam;
	if (queue->SendToBack(&command, 0) != TQueue::qsrPass)
		namPending = false;
}

bool TFileSystemTask::requestIr(TFsBrowser::browse_command_t action)
{
	if (irBusy() || namPending) return false;
	if (action != TFsBrowser::bcLoadImp && action != TFsBrowser::bcPrev &&
		action != TFsBrowser::bcNext && action != TFsBrowser::bcAction &&
		action != TFsBrowser::bcRestoreImp) return false;

	irAction = action;
	irAbandoned = false;
	irPending = true;

	auto command = TFsBrowser::bcIrUi;
	if (queue->SendToBack(&command, 0) == TQueue::qsrPass) return true;

	irPending = false;
	return false;
}

bool TFileSystemTask::takeIrResponse(IrView& view)
{
	taskENTER_CRITICAL();
	const bool ready = irReady;
	if (ready)
	{
		view = irView;
		irReady = false;
	}
	taskEXIT_CRITICAL();

	return ready;
}

void TFileSystemTask::abandonIrResponse()
{
	taskENTER_CRITICAL();
	irAbandoned = true;
	irReady = false;
	taskEXIT_CRITICAL();
}
#endif
