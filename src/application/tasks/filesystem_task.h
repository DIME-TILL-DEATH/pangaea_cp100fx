#ifndef __FILESYSTEM_TASK_H__
#define __FILESYSTEM_TASK_H__

#include "appdefs.h"
#include "fs_browser.h"
#include "preset.h"
#include "../storage/nam_library.h"

class TFileSystemTask: public TTask
{
public:
	TFileSystemTask();
	virtual ~TFileSystemTask();

	typedef enum
	{
		rpFileLoaded,
		rpFileInvalid,
		rpFileSelected,
		rpDirSelected,
		rpIrLinkError,
		rpIrDspError,
		rpIrTimeout
	} TResponseType;

	typedef struct
	{
		fs_object_type_t type;
		char name[CAB_NAME_STRING_SIZE];
		uint8_t *buffer;
	} TResponseFile;

	typedef struct
	{
		TResponseType responseType;
		union
		{
			TResponseFile file;
		};
	} TResponse;

	void SendCommand(TFsBrowser::browse_command_t browse_command);
	void SendCommandFromISR(TFsBrowser::browse_command_t browse_command, BaseType_t *HigherPriorityTaskWoken);
	void SendResponse(const TResponse &response);
	TFileSystemTask::TResponse GetResponseBlocking();

	fs_object_t& Object() { return object; }

#ifdef __MONO_MOD__
	void requestNam(Nam::Action action);
	void cardRemoved() { library.cancelRead(); }
	bool namBusy() const { return namPending; }
	Nam::View namView() const { return library.view(); }

	// One asynchronous panel request, separate from the legacy Console reply queue.
	struct IrView
	{
		TResponseType response = rpFileInvalid;

		unsigned fileIndex = 0, fileCount = 0;
		Ir::WavFormat format{};

		int dspError = -1; // no validated DSP status
		fs_object_type_t type = fotUnknown;

		char directory[_MAX_LFN + 1] = {};
		char name[_MAX_LFN + 1] = {};
	};

	bool requestIr(TFsBrowser::browse_command_t action);
	bool takeIrResponse(IrView& view);
	void abandonIrResponse();
	bool irResponseReady() const { return irReady; }
	bool irBusy() const { return irPending || irReady; }
	bool irWorking() const { return irPending; }
#endif

private:
#ifdef __MONO_MOD__
	Nam::Library library;
	Nam::Action namAction = Nam::Action::Open;
	volatile bool namPending = false;

	TFsBrowser::browse_command_t irAction = TFsBrowser::bcLoadImp;
	IrView irView;

	volatile bool irPending = false;
	volatile bool irReady = false;
	bool irAbandoned = false;
	bool irDispatch = false; // only the filesystem task writes this flag
#endif
	void Code() override;

	TQueue *queue;
	TQueue *responseQueue;

	fs_object_t object;

	bool impulseDirectoryExist;
};

extern TFileSystemTask *FileSystemTask;
extern TFsBrowser *fileBrowser;

#endif /*__FILESYSTEM_TASK_H__*/
