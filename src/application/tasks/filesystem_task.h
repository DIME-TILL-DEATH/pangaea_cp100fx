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
#endif
private:
#ifdef __MONO_MOD__
    Nam::Library library;
    Nam::Action namAction = Nam::Action::Open;
    volatile bool namPending = false;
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
