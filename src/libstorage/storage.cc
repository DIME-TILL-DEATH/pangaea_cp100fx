
#include "appdefs.h"
#include  "storage.h"

#include "AT45DB321.h"


#define SIZE (4u * (1024u - 1u) * 1024u)
#define BLK_SIZE  512
#define BLK_COUNT (SIZE / BLK_SIZE)
#define STORAGE_LUN_NBR  1


namespace {
volatile unsigned applicationUsers;
volatile bool exported;

class IrqGuard {
    uint32_t saved;
public:
    IrqGuard() : saved(__get_PRIMASK()) { __disable_irq(); }
    ~IrqGuard() { if (!saved) __enable_irq(); }
};

bool rangeValid(uint32_t lba, uint16_t count)
{
    return lba < BLK_COUNT && count <= BLK_COUNT - lba;
}

DRESULT readBlocks(uint8_t* buf, uint32_t lba, uint16_t count)
{
    if (!rangeValid(lba, count)) return RES_PARERR;

    for (uint16_t i = 0; i < count; ++i) {
        AT45DB321_Mm_to_Buf(1, lba + i);
        AT45DB321_ReadBuffer(1, buf + i * BLK_SIZE, 0, BLK_SIZE);
    }
    return RES_OK;
}

DRESULT writeBlocks(const uint8_t* buf, uint32_t lba, uint16_t count)
{
    if (!rangeValid(lba, count)) return RES_PARERR;

    for (uint16_t i = 0; i < count; ++i) {
        AT45DB321_WriteBuffer(1, buf + i * BLK_SIZE, 0, BLK_SIZE);
        AT45DB321_Buf_to_Mm(1, lba + i);
        while (AT45DB321_WaitReady() == 0) {}
    }
    return RES_OK;
}
}

bool storage_app_enter()
{
    IrqGuard guard;
    if (exported) return false;
    ++applicationUsers;
    return true;
}

void storage_app_leave()
{
    IrqGuard guard;
    if (applicationUsers) --applicationUsers;
}

bool storage_begin_export()
{
    IrqGuard guard;
    if (exported || applicationUsers) return false;
    exported = true;
    return true;
}

void storage_end_export()
{
    IrqGuard guard;
    exported = false;
}

bool storage_is_exported() { return exported; }
DSTATUS storage_initialize() { return exported ? STA_NOINIT : 0; }
DSTATUS storage_get_status() { return exported ? STA_NOINIT : 0; }
uint8_t storage_get_lun_number() { return STORAGE_LUN_NBR; }
uint32_t storage_get_block_count() { return BLK_COUNT; }
uint32_t storage_get_block_size() { return BLK_SIZE; }

DRESULT storage_read(uint8_t* buf, uint32_t lba, uint16_t count)
{
    if (!storage_app_enter()) return RES_NOTRDY;
    const auto result = readBlocks(buf, lba, count);
    storage_app_leave();
    return result;
}

DRESULT storage_write(const uint8_t* buf, uint32_t lba, uint16_t count)
{
    if (!storage_app_enter()) return RES_NOTRDY;
    const auto result = writeBlocks(buf, lba, count);
    storage_app_leave();
    return result;
}

DRESULT storage_export_read(uint8_t* buf, uint32_t lba, uint16_t count)
{
    return exported ? readBlocks(buf, lba, count) : RES_NOTRDY;
}

DRESULT storage_export_write(const uint8_t* buf, uint32_t lba, uint16_t count)
{
    return exported ? writeBlocks(buf, lba, count) : RES_NOTRDY;
}

DRESULT storage_ioctl(uint8_t command, void* params)
{
    if (exported) return RES_NOTRDY;

    switch (command) {
    case CTRL_SYNC: return RES_OK;
    case GET_SECTOR_SIZE:
        *static_cast<unsigned int*>(params) = 0;
        return RES_PARERR;
    case GET_SECTOR_COUNT:
        *static_cast<DWORD*>(params) = BLK_COUNT;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *static_cast<DWORD*>(params) = storage_get_block_size();
        return RES_OK;
    case CTRL_ERASE_SECTOR: return RES_ERROR;
    default: return RES_PARERR;
    }
}


#include "sdcard_diskio.h"

void disk_set_io_fn(BYTE drv , storage_fn_t* storage_fn)
{
  switch( drv )
  {
     case 1:
        storage_fn[drv].storage_get_status = storage_get_status ;
        storage_fn[drv].storage_initialize = storage_initialize ;
        storage_fn[drv].storage_ioctl = storage_ioctl ;
        storage_fn[drv].storage_read = storage_read ;
        storage_fn[drv].storage_write = storage_write ;
        break;
     case 0:
        storage_fn[drv].storage_get_status = sdcard_disk_status ;
        storage_fn[drv].storage_initialize = sdcard_disk_initialize ;
        storage_fn[drv].storage_ioctl = sdcard_disk_ioctl ;
        storage_fn[drv].storage_read = sdcard_disk_read ;
        storage_fn[drv].storage_write = sdcard_disk_write ;
        break;
  }
}
