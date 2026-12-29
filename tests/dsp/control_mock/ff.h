#pragma once
#include <stdint.h>
#define _MAX_LFN 255
enum FRESULT { FR_OK, FR_NO_PATH, FR_DISK_ERR };
enum { FA_READ = 1, AM_DIR = 16, AM_HID = 2, AM_SYS = 4 };
using UINT = unsigned;
struct FIL { unsigned file, fsize, pos, pass; };
struct DIR { unsigned index, depth; };
struct FILINFO { char fname[13]; char* lfname; unsigned lfsize, fattrib; };
inline unsigned f_size(const FIL* file) { return file->fsize; }
FRESULT f_open(FIL*, const char*, unsigned);
FRESULT f_close(FIL*);
FRESULT f_lseek(FIL*, unsigned);
FRESULT f_read(FIL*, void*, unsigned, UINT*);
FRESULT f_opendir(DIR*, const char*);
FRESULT f_readdir(DIR*, FILINFO*);
FRESULT f_closedir(DIR*);
