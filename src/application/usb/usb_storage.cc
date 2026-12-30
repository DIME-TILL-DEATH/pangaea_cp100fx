#include "tinyusb_sdk.h"
#include "device.h"
#include "storage.h"

namespace {
bool ejected;
uint8_t scratch[512];

bool ready(uint8_t lun)
{
    return lun == 0 && usb_storage_mode() && storage_is_exported() && !ejected;
}

bool check(uint8_t lun, uint32_t lba, uint32_t offset, uint32_t size)
{
    if (!ready(lun)) {
        tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0);
        return false;
    }

    const uint64_t end = uint64_t(lba) * 512u + offset + size;
    if (end > uint64_t(storage_get_block_count()) * 512u || storage_get_block_size() != 512u) {
        tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0);
        return false;
    }
    return true;
}

int32_t transfer(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t* data,
                 uint32_t size, bool write)
{
    if (!check(lun, lba, offset, size)) return -1;

    lba += offset / 512;
    offset %= 512;
    uint32_t remaining = size;
    while (remaining) {
        uint32_t n = 512 - offset;
        if (n > remaining) n = remaining;
        DRESULT result;

        if (!offset && n == 512) {
            result = write ? storage_export_write(data, lba, 1)
                           : storage_export_read(data, lba, 1);
        } else {
            // TinyUSB may deliver a partial logical block.
            result = storage_export_read(scratch, lba, 1);
            if (result == RES_OK) {
                if (write) {
                    kgp_sdk_libc::memcpy(scratch + offset, data, n);
                    result = storage_export_write(scratch, lba, 1);
                } else {
                    kgp_sdk_libc::memcpy(data, scratch + offset, n);
                }
            }
        }

        if (result != RES_OK) {
            tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, write ? 0x0c : 0x11, 0);
            return -1;
        }
        remaining -= n;
        data += n;
        offset = 0;
        ++lba;
    }
    return int32_t(size);
}
}

namespace Usb {
void storageReset() { ejected = false; }
}

extern "C" void tud_msc_inquiry_cb(uint8_t, uint8_t vendor[8], uint8_t product[16], uint8_t rev[4])
{
    kgp_sdk_libc::memcpy(vendor, "AMT     ", 8);
    kgp_sdk_libc::memcpy(product, "CP100FX Storage ", 16);
    kgp_sdk_libc::memcpy(rev, "1.00", 4);
}

extern "C" uint8_t tud_msc_get_maxlun_cb()
{
    return storage_get_lun_number(); // TinyUSB converts count to max index
}

extern "C" bool tud_msc_test_unit_ready_cb(uint8_t lun)
{
    if (ready(lun)) return true;
    tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0);
    return false;
}

extern "C" void tud_msc_capacity_cb(uint8_t lun, uint32_t* count, uint16_t* size)
{
    *count = ready(lun) ? storage_get_block_count() : 0;
    *size = uint16_t(storage_get_block_size());
}

extern "C" bool tud_msc_is_writable_cb(uint8_t lun) { return ready(lun); }

extern "C" bool tud_msc_start_stop_cb(uint8_t lun, uint8_t, bool start, bool loadEject)
{
    if (lun || !usb_storage_mode() || !storage_is_exported()) return false;
    if (loadEject) ejected = !start;
    return true;
}

extern "C" int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset,
                                      void* data, uint32_t size)
{
    return transfer(lun, lba, offset, static_cast<uint8_t*>(data), size, false);
}

extern "C" int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset,
                                       uint8_t* data, uint32_t size)
{
    return transfer(lun, lba, offset, data, size, true);
}

extern "C" int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const cmd[16], void*, uint16_t)
{
    // SYNCHRONIZE CACHE: the existing DataFlash write API is synchronous.
    if (cmd[0] == 0x35 && ready(lun)) return 0;
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0);
    return -1;
}
