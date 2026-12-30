#include "fs_browser.h"

#include "storage.h"
#include "system.h"
#include "eeprom.h"

#include "filesystem_task.h"
#include "ui_task.h"
#ifdef __MONO_MOD__
#include "sharc_task.h"
#include "dsp_control/ir_transfer.h"
#include "storage/ir_wav.h"
#endif

//------------------------------------------------------------------------

uint8_t TFsBrowser::impulseDirExist = 0;

#ifdef __MONO_MOD__
// One FileSystemTask producer for preview, confirmation and restore.
static TFileSystemTask::TResponseType uploadIr(const uint8_t* pcm,
											  TFileSystemTask::TResponseType success)
{
	static uint16_t id;
	if (++id == 0) ++id;
	// Re-entering the browser, confirming or restoring the same image
	// must not write a second bank if DSP status already confirms its CRC.
	switch (Ir::upload(pcm, IR_IMAGE_BYTES, *SharcTask, id, true))
	{
	case Ir::Result::Playing: return success;
	case Ir::Result::LinkError: return TFileSystemTask::rpIrLinkError;
	case Ir::Result::Timeout: return TFileSystemTask::rpIrTimeout;
	case Ir::Result::Invalid: return TFileSystemTask::rpFileInvalid;
	default: return TFileSystemTask::rpIrDspError;
	}
}
#endif

TFsBrowser::TFsBrowser()
{
	fs_object_list.reserve(maxDisaplyObjects);
	currentObject.type = fotUnknown;
};

void TFsBrowser::Browse(const browse_command_t browse_command, fs_object_t& object)
{
    #ifdef __MONO_MOD__
	irFormat = Ir::WavFormat{};
    #endif
	// An empty directory or removed card must never dereference the iterator.
	if ((currentObject.type == fotUnknown) && (browse_command == bcCurrent ||
		browse_command == bcPrev || browse_command == bcNext ||
		browse_command == bcLoadImp || browse_command == bcAction)) {
		object = fs_object_t{};
		object.type = fotUnknown;
		if (browse_command != bcCurrent)
		{
			TFileSystemTask::TResponse response{};
			response.responseType = TFileSystemTask::rpFileInvalid;
			FileSystemTask->SendResponse(response);
		}
		return;
	}
	emb_string tmp;
	switch (browse_command)
	{
		case bcFsMount:
		{
			tmp = "0:IMPULSE";
			FsMount(tmp);
			break;
		}

		case bcFsUmount:
		{
			FsUmount();
			break;
		}

		case bcCurrent:
		{
			object = currentObject;
			break;
		}

		case bcPrev:
		{
			PrevObject(object);
			ActionSelect(object);
			break;
		}

		case bcNext:
		{
			NextObject(object);
			ActionSelect(object);
			break;
		}

		case bcLoadImp:
		{
			object = currentObject;
			ActionSelect(object);
			break;
		}

		case bcAction:
		{
			TFileSystemTask::TResponse response{};

			if(currentObject.type == fotDir)
			{
				// up to /IMPULSE imposible... oops...
				if((curr_dir_name=="IMPULSE" && curr_dir_level=="/") && (currentObject.name==".."))
				{
					object.name = "..";
					object.type = fotDir;
				}
				else
				{
					SelectDir(currentObject);
					if (currentObject.type != fotUnknown) object = currentObject;
					else
					{
						object = fs_object_t{};
						object.type = fotUnknown;
					}
				}

				TFileSystemTask::TResponse response{};
				response.responseType = TFileSystemTask::rpDirSelected;
				FileSystemTask->SendResponse(response);
				break;
			}

			if(currentObject.type==fotFile)
			{
				if(LoadImpulse(object))
				{
#ifdef __MONO_MOD__
					response.responseType = uploadIr(tempCabBuffer, TFileSystemTask::rpFileSelected);
					if (response.responseType != TFileSystemTask::rpFileSelected)
					{
						FileSystemTask->SendResponse(response);
						break;
					}
#endif
					emb_string tmp = global_path;
					tmp.resize(_MAX_LFN);
					kgp_sdk_libc::memcpy(currentPreset.currentImpulsePath, tmp.c_str(), _MAX_LFN);

					tmp = FileSystemTask->Object().name;
					tmp.resize(_MAX_LFN);
					kgp_sdk_libc::memcpy(currentPreset.currentImpulseName, tmp.c_str(), _MAX_LFN);

					response.responseType = TFileSystemTask::rpFileSelected;
					response.file.buffer = &tempCabBuffer[0];

					kgp_sdk_libc::memset(response.file.name, 0 , CAB_NAME_STRING_SIZE);
					kgp_sdk_libc::memcpy(response.file.name, object.name.c_str(),
										object.name.size() < CAB_NAME_STRING_SIZE - 1 ?
										object.name.size() : CAB_NAME_STRING_SIZE - 1);
					response.file.name[CAB_NAME_STRING_SIZE - 1 - 1] = 0;
				}
				else
				{
					response.responseType = TFileSystemTask::rpFileInvalid;
				}
				FileSystemTask->SendResponse(response);
				break;
			}
			// Even an unknown entry must complete the waiting request.
			response.responseType = TFileSystemTask::rpFileInvalid;
			FileSystemTask->SendResponse(response);
			break;
		}

#ifdef __MONO_MOD__
		case bcRestoreImp:
		{
			TFileSystemTask::TResponse response{};
			response.responseType = currentPreset.cab1NameSize
				? uploadIr(currentPreset.cab1Data, TFileSystemTask::rpFileLoaded)
				: TFileSystemTask::rpFileLoaded;
			FileSystemTask->SendResponse(response);
			break;
		}
#endif

		case bcStartup:
		{
			currentObject = object;
			SelectDir(currentObject);
			object = currentObject;
			break;
		}

		default:
			//rmsg( "TFsBrowser::Browse UNKNOWN COMMAND \n" ) ;
		break;
	}
}

//---------------------------------------------------------------
FRESULT TFsBrowser::FsMount(const emb_string &init_dir)
{
	// монтирование раздела  №0
	fs_res = f_mount(&fs, "0:", 1);

	if(fs_res!=FR_OK)
		return fs_res;

	fs_object_t object;
	object.name = init_dir;
	object.type = fotDir;
	curr_dir_name = "0:IMPULSE";
	curr_dir_level = "*";

	currentObject = object;

	impulseDirExist = 1;
	SelectDir(object);
	// Cards used for NAM may have no IR files at all.
	if (currentObject.type != fotUnknown) PrevObject(object);
	else impulseDirExist = 0;

	return fs_res;
}
//---------------------------------------------------------------
FRESULT TFsBrowser::FsUmount()
{
	impulseDirExist = 0;
	position = {};
	currentObject = fs_object_t{};
	currentObject.type = fotUnknown;
	fs_object_list.clear();
	return f_mount(0, "0:", 0);
}
//---------------------------------------------------------------
static bool acceptsImpulse(const char* name)
{
	return DirectoryEntries::extension(name, "wav");
}

void TFsBrowser::move(DirectoryEntries::Step step, fs_object_t& object)
{
	char selected[_MAX_LFN + 1] = {};

	if (currentObject.name.size() <= _MAX_LFN)
		kgp_sdk_libc::strcpy(selected, currentObject.name.c_str());
	bool folder = currentObject.type == fotDir;
	const bool includeParent = !(curr_dir_name == "IMPULSE" && curr_dir_level == "/");

	DirectoryEntries::Position next{};
	const FRESULT result = DirectoryEntries::select(".", includeParent, acceptsImpulse,
		[]() { return true; }, step, selected, folder, next);

	if (result == FR_OK)
	{
		currentObject = fs_object_t{};
		currentObject.name = selected;
		currentObject.dir = CurrDir();
		currentObject.type = !selected[0] ? fotUnknown : folder ? fotDir : fotFile;
		position = next;
	}
	else
	{
		currentObject = fs_object_t{};
		currentObject.type = fotUnknown;
		position = {};
	}

	object = currentObject;
}

void TFsBrowser::NextObject(fs_object_t& object)
{
	move(DirectoryEntries::Step::Next, object);
}

void TFsBrowser::PrevObject(fs_object_t& object)
{
	move(DirectoryEntries::Step::Previous, object);
}

void TFsBrowser::SelectFile(const fs_object_t& object)
{
	currentObject = object;
	currentObject.type = fotFile;
	fs_object_t selected;
	move(DirectoryEntries::Step::Exact, selected);
}

//----------------------------------------------------------------
void TFsBrowser::ActionSelect(fs_object_t &object)
{
	TFileSystemTask::TResponse response{};

	if(object.type == fotFile)
	{
		if(LoadImpulse(object))
		{
#ifdef __MONO_MOD__
			response.responseType = uploadIr(tempCabBuffer, TFileSystemTask::rpFileLoaded);
			if (response.responseType != TFileSystemTask::rpFileLoaded)
			{
				FileSystemTask->SendResponse(response);
				return;
			}
#else
			response.responseType = TFileSystemTask::rpFileLoaded;
#endif
			response.file.buffer = &tempCabBuffer[0];

			kgp_sdk_libc::memset(response.file.name, 0 , CAB_NAME_STRING_SIZE);
			kgp_sdk_libc::memcpy(response.file.name, object.name.c_str(),
										object.name.size() < CAB_NAME_STRING_SIZE - 1 ?
										object.name.size() : CAB_NAME_STRING_SIZE - 1);
			response.file.name[CAB_NAME_STRING_SIZE - 1 - 1] = 0;
		}
		else
		{
			response.responseType = TFileSystemTask::rpFileInvalid;
		}
	}
	else
	{
		response.responseType = TFileSystemTask::rpDirSelected;
	}
	FileSystemTask->SendResponse(response);
}

bool TFsBrowser::LoadImpulse(fs_object_t &object)
{
	object = currentObject;

	emb_string err;
	return GetDataFromFile(tempCabBuffer, err);
}

//---------------------------------------------------------------
bool TFsBrowser::GetDataFromFile(uint8_t *buff, emb_string &err_msg)
{
	FIL f;
	FRESULT fs_res = f_open(&f, currentObject.name.c_str(), FA_READ);
	if(fs_res!=FR_OK)
	{
		err_msg = f_err2str(fs_res);
		////rmsg( "f_open %s:  %s", currentObject.name.c_str() , err_msg.c_str());
		currentObject.full_dir = emb_string("");
		return false;
	}

#ifdef __MONO_MOD__
	// Reject unsupported WAVs and close the file before any path lookup.
	// In particular a wrong sample rate never reaches uploadIr().
	const bool valid = Ir::readWav(f, buff, &irFormat);
	const FRESULT closed = f_close(&f);
	if (!valid || closed != FR_OK)
	{
		err_msg = "Invalid IR WAV";
		return false;
	}

	char path[_MAX_LFN + 1] = {};
	if (f_getcwd(path, sizeof path) != FR_OK)
	{
		err_msg = "SD directory error";
		return false;
	}
	currentObject.full_dir = emb_string(path);
	global_path = emb_string(path);

	err_msg = "read cab data OK";
	return true;
#else
	char path[_MAX_LFN + 1] = {};
	if (f_getcwd(path, sizeof path) != FR_OK)
	{
		f_close(&f);
		err_msg = "SD directory error";
		return false;
	}
	currentObject.full_dir = emb_string(path);
	global_path = emb_string(path);

	f_lseek(&f, 0);
	//  read header and check as RIFF
	char header[5] = {0, 0, 0, 0, 0};
	UINT br;
	fs_res = f_read(&f, header, 4, &br);
	if(kgp_sdk_libc::strcmp(header, "RIFF"))
	{
		err_msg = "unsupported format  (no RIFF headr)";
		f_close(&f);
		////rmsg(err_msg.c_str());
		return false;
	}
	// read header and check as MONO
	fs_res = f_lseek(&f, 22);
	uint16_t chanal_count;
	fs_res = f_read(&f, (void*)&chanal_count, 2, &br);
	if(chanal_count!=1)
	{
		err_msg = "unsupported format  (no MONO channel sets)";
		f_close(&f);
		////rmsg(err_msg.c_str());
		return false;
	}
	// read header and check as sample rate 48000
	fs_res = f_lseek(&f, 24);
	uint32_t sample_rate;
	fs_res = f_read(&f, (void*)&sample_rate, 4, &br);
	if(sample_rate != 48000)
	{
		err_msg = "unsupported format  (no 48000 sample rate sets)";
		f_close(&f);
		//rmsg(err_msg.c_str());
		return false;
	}
//-----------------------------------------------------------------------------------------------
	// read cabinet data size
	fs_res = f_lseek(&f, 40);
	uint32_t file_size;
	fs_res = f_read(&f, (void*)&file_size, 4, &br);

#ifdef __MONO_MOD__
	if(System::cab_type != CAB_CONFIG_STEREO)
	{
		if(file_size > CAB_DATA_SIZE * 2)
			file_size = CAB_DATA_SIZE * 2;
	}
	else
	{
		if(file_size > CAB_DATA_SIZE )
			file_size = CAB_DATA_SIZE;
	}
#endif

#ifdef __STEREO_MOD__
	if(file_size > CAB_DATA_SIZE )
		file_size = CAB_DATA_SIZE;
#endif

	// read cabinet data
	kgp_sdk_libc::memset(buff, 0, CAB_DATA_SIZE * 2);
	fs_res = f_lseek(&f, 44);
	while(1)
	{
		if(file_size > 512)
		{
			f_read(&f, buff, 512, &br);
			buff += 512;
			file_size -= 512;
		}
		else
		{
			f_read(&f, buff, file_size, &br);
			break;
		}
	}

	fs_res = f_close(&f);
	err_msg = "read cab data OK";

	return true;
#endif
}

//---------------------------------------------------------------

bool TFsBrowser::CreateFile(const fs_object_t &object)
{
	FIL irFile;
	FRESULT res = f_open(&irFile, object.name.c_str(), FA_WRITE | FA_OPEN_ALWAYS);

	if (res == FR_OK)
	{
		fs_created_file_object = object;
		f_close(&irFile);
		UpdateDirList();
		return true;
	}
	else return false;
}

bool TFsBrowser::AppendDataToFile(char* buffer, uint16_t dataSize)
{
	FIL irFile;
	FRESULT res = f_open(&irFile, fs_created_file_object.name.c_str(), FA_WRITE | FA_OPEN_EXISTING);
	if (res == FR_OK)
	{
		f_lseek(&irFile, f_size(&irFile));
		f_write(&irFile, buffer, dataSize, 0);
		f_close(&irFile); // can write to file. Path correct
		return true;
	}
	return false;
}

void TFsBrowser::RemoveObject(const fs_object_t &object)
{
	FRESULT res;
	FILINFO fno;

#if _USE_LFN
	static char lfn[_MAX_LFN + 1];
	lfn[0] = 0 ;
	fno.lfname = lfn;
	fno.lfsize = sizeof lfn;
#endif

	res = f_stat(object.name.c_str(), &fno);

	if(res != FR_OK || fno.fname[0] == 0) return;
	if((fno.fname[0] == '.' && fno.fname[1] == 0) || (fno.fname[1] == '.' && fno.fname[2] == 0)) return;

	if(fno.fattrib & AM_DIR)
	{
		res = DeleteDirectoryRecursive(object.name.c_str());
		if(res == FR_OK)
		{
			f_unlink(object.name.c_str());
		}
	}
	else
	{
		f_unlink(object.name.c_str());
	}

	UpdateDirList();
}

FRESULT TFsBrowser::DeleteDirectoryRecursive(const char* path)
{
	FRESULT res;
	DIR dir;
	FILINFO fno;

#if _USE_LFN
	static char lfn[_MAX_LFN + 1];
	lfn[0] = 0 ;
	fno.lfname = lfn;
	fno.lfsize = sizeof lfn;
#endif

	res = f_opendir(&dir, path);
	if (res != FR_OK)
	{
		return res;
	}

	while (1)
	{
		res = f_readdir(&dir, &fno);
		if (res != FR_OK || fno.fname[0] == 0) break;

		// Пропускаем . и ..
		if ((fno.fname[0] == '.' && fno.fname[1] == 0) || (fno.fname[1] == '.' && fno.fname[2] == 0)) continue;

		std::emb_string fullPath(path);
		fullPath += "/";
		fullPath += fno.fname;

		if (fno.fattrib & AM_DIR)
		{
			res = DeleteDirectoryRecursive(fullPath.c_str());
			if (res == FR_OK)
			{
				res = f_unlink(fullPath.c_str());
			}
		}
		else
		{
			res = f_unlink(fullPath.c_str());
		}

		if (res != FR_OK) break;
	}

	f_closedir(&dir);
	return res;
}

void TFsBrowser::RenameObject(const fs_object_t &srcObject, const fs_object_t &dstObject)
{
	f_rename(srcObject.name.c_str(), dstObject.name.c_str());
	UpdateDirList();
}
//---------------------------------------------------------------
void TFsBrowser::CreateDir(fs_object_t create_object)
{
	f_mkdir(create_object.name.c_str());
	UpdateDirList();
}
//---------------------------------------------------------------
void TFsBrowser::SelectDir(fs_object_t select_object)
{
	FRESULT res;
	static char lfn[_MAX_LFN + 1];
	lfn[0] = 0;

	res = f_chdir(select_object.name.c_str());

	if(res!=FR_OK)
	{
		impulseDirExist = 0;
		return;
	}

	fs_object_list.clear();

	const emb_string curr_dir_name_tmp(curr_dir_name);
	f_getcwd(lfn, _MAX_LFN);
	CollapseAbsPath(lfn, curr_dir_name, curr_dir_level);

	UpdateDirList();

	if (select_object.name == "..")
	{
		currentObject.name = curr_dir_name_tmp;
		currentObject.type = fotDir;
		fs_object_t selected;
		move(DirectoryEntries::Step::Open, selected);
	}
	if (select_object.startup.size())
	{
		currentObject.name = select_object.startup;
		currentObject.type = fotFile;
		fs_object_t selected;
		move(DirectoryEntries::Step::Open, selected);
	}
}

void TFsBrowser::UpdateDirList()
{
	fs_object_list.clear();
	position = {};
	// The bounded snapshot is retained solely for the legacy List API.
	// The directory cursor below is independent of this snapshot.
	const emb_string directory = CurrDir();
	const bool includeParent = !(curr_dir_name == "IMPULSE" && curr_dir_level == "/");
	const auto result = DirectoryEntries::scan(".", includeParent, acceptsImpulse,
		[&](const char* name, bool folder)
		{
			if (!folder) ++position.total;
			fs_object_t object;
			object.name = name;
			object.dir = directory;
			object.type = folder ? fotDir : fotFile;
			if (fs_object_list.size() == maxDisaplyObjects)
			{
				if (!sort_fs_object()(object, fs_object_list.back())) return;
				fs_object_list.pop_back();
			}
			const auto at = std::lower_bound(fs_object_list.begin(), fs_object_list.end(),
											object, sort_fs_object());
			fs_object_list.insert(at, object);
		}, []() { return true; });
	currentObject = fs_object_t{};
	currentObject.type = fotUnknown;
	if (result != FR_OK)
	{
		fs_object_list.clear();
		position = {};
	}
	else if (!fs_object_list.empty())
	{
		currentObject = fs_object_list.front();
		position.index = currentObject.type == fotFile ? 1u : 0u;
	}
}

DirectoryEntries::Position TFsBrowser::FilePosition() const
{
	return position;
}

emb_string TFsBrowser::CurrDir(bool collapsedPath) const
{
	if(collapsedPath)
		return curr_dir_level+curr_dir_name;
	else
	{
	#if _USE_LFN
		FILINFO fno;
		char *fn; /* This function is assuming non-Unicode cfg. */

	    static char lfn[_MAX_LFN + 1];
	    lfn[0] = 0 ;
	    fno.lfname = lfn;
	    fno.lfsize = sizeof lfn;

		f_getcwd(lfn, _MAX_LFN);
		return lfn;
	#else
		return 0;
	#endif
	}
}

void TFsBrowser::CollapseAbsPath(char *abs_path, emb_string &name, emb_string &level)
{
	level = abs_path;
	size_t pos = level.find_last_of('/');
	name = level.substr(pos+1);
	size_t slash_count = 0;
	for(auto &symbol : level)
		if(symbol=='/')
			slash_count++;
	level.assign(slash_count, '/');
}
