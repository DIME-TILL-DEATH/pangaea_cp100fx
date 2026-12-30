#ifndef __FS_BROWSER_H__
#define __FS_BROWSER_H__

#include "appdefs.h"
#include "ff.h"
#include "storage/directory_entries.h"
#ifdef __MONO_MOD__
#include "storage/ir_wav.h"
#endif
#include <vector>
#include <algorithm>

using namespace std;

typedef enum
{
	fotFile,
	fotDir,
	fotUnknown
} fs_object_type_t;

typedef struct
{
	emb_string name; // имя файла или каталога
	emb_string dir; // родительская директория файла с уровнем вложенности в виде симвлов звездочек
	emb_string full_dir;
	emb_string startup;
	fs_object_type_t type; // тип объекта
} fs_object_t;

typedef vector<fs_object_t> fs_object_list_t;

typedef void (*outstr_func_t)(const emb_string &string);

class TFsBrowser
{
public:

	typedef enum
	{
		bcFsMount,
		bcFsUmount,
		bcCurrent,
		bcPrev,
		bcNext,
		bcAction,
		bcLoadImp,
		bcStartup,
#ifdef __MONO_MOD__
		bcNam,
		bcRestoreImp,
		bcIrUi,
#endif
	} browse_command_t;

	TFsBrowser();
	~TFsBrowser() {};

	void Browse(browse_command_t browse_command, fs_object_t &object);

	bool GetDataFromFile(uint8_t *cab_data, emb_string &err_msg);

	emb_string CurrDir(bool collapsedPath = true) const;
	const fs_object_t* CurrentObject() const
	{
		return currentObject.type == fotUnknown ? nullptr : &currentObject;
	}

	void ActionSelect(fs_object_t &object);
	bool LoadImpulse(fs_object_t &object);

	static uint8_t impulseDirExist;

	void PrevObject(fs_object_t &object);
	void NextObject(fs_object_t &object);

	void CreateDir(fs_object_t object);
	void SelectDir(fs_object_t object);

	void SelectFile(const fs_object_t &object);
	bool CreateFile(const fs_object_t &object);
	bool AppendDataToFile(char* buffer, uint16_t dataSize);
	void RemoveObject(const fs_object_t &object);
	void RenameObject(const fs_object_t &srcObject, const fs_object_t &dstObject);

	const fs_object_list_t& List() const {return fs_object_list;}
	DirectoryEntries::Position FilePosition() const;
#ifdef __MONO_MOD__
	Ir::WavFormat LastIrFormat() const { return irFormat; }
#endif
	void CollapseAbsPath(char *abs_path, emb_string &name, emb_string &level);

	FRESULT FsMount(const emb_string &init_dir);
	FRESULT FsUmount();

private:

	fs_object_list_t fs_object_list;
	fs_object_t currentObject{};
	DirectoryEntries::Position position{};

	void move(DirectoryEntries::Step step, fs_object_t& object);

	fs_object_t fs_created_file_object;

	emb_string curr_dir_name;
	emb_string curr_dir_level;
	emb_string global_path;

	FATFS fs;
	FRESULT fs_res;

	static constexpr uint8_t maxDisaplyObjects = 64;

#ifdef __MONO_MOD__
	Ir::WavFormat irFormat{};
#endif

	void UpdateDirList();
	FRESULT DeleteDirectoryRecursive(const char* path);

	struct sort_fs_object /*: public std::binary_function<fs_object_t, fs_object_t, bool>*/
	{
		inline bool operator()(const fs_object_t &a, const fs_object_t &b) const
		{
			return DirectoryEntries::compare(a.name.c_str(),a.type == fotDir,
				b.name.c_str(), b.type == fotDir) < 0;
		}
		;
	};
};

#endif /* __FS_BROWSER_H__ */
