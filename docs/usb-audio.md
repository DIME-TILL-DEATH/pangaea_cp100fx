# USB — feature/usb-audio, stage 1

Base: feature/ir-control (54d5a17). No changes to the paired SHARC firmware, SPI protocol, codec/I2S initialization or DSP algorithms. The main preset screen opens LegacyModulesMenu again; DEV_BOARD SB4 = Down, SB5 = Up.

## Stack and build

TinyUSB 0.18.0 (86ad6e56c1700e85f1c5678607a762cfe3aa2f47), MIT, pinned Git submodule at third_party/tinyusb. No Cube/HAL migration. The existing SDK_embedded/FreeRTOS build compiles only the selected TinyUSB device, class and Synopsys DWC2 units via src/libusb. Initialize the submodule before building:

    git submodule update --init third_party/tinyusb
    make -C src MODIFICATION=DEV_BOARD

Clean as usual when changing firmware configurations. Host descriptor test: sh tests/usb/run.sh (requires initialized submodule and host C compiler).

## Profiles

The existing UsbMenu selects one profile before attaching. Audio + Serial is a single composite device (CDC ACM + UAC2); Usb drive is a separate MSC device. MSC is not concurrent with audio or CDC. The STM32F405 FS controller has four endpoint numbers including EP0, so no CDC notification endpoint is used. Whether all host CDC drivers accept this must be verified.

| Profile/class | Interface | Endpoint | Format |
|---|---:|---|---|
| CDC control | 0 | EP0 only | ACM line requests |
| CDC data | 1 | OUT 01 / IN 81 | bulk 64 B |
| UAC2 control | 2 | EP0 only | fixed internal 48 kHz clock |
| UAC2 playback | 3 | OUT 02 / IN 83 feedback | async ISO PCM16 stereo, max 196 B; 16.16 feedback 4 B |
| UAC2 capture | 4 | IN 82 | async ISO PCM16 stereo, max 196 B |
| MSC (separate) | 0 | OUT 01 / IN 81 | BOT/SCSI, bulk 64 B |

Audio streaming interfaces use alternate setting 0 (idle) and 1 (streaming). Current development VID/PIDs: FF00:0009 (composite) and FF00:000A (MSC); the distinct identities avoid stale host descriptor caches. They are NOT an assigned production VID/PID. Serial string comes from MCU UID.

## Source ownership

- src/include/usb_layout.h, tusb_config.h: one endpoint/layout and stack configuration.
- src/application/periphery/usb_hw.cc: OTG FS clocks, PA11/PA12, IRQ, PA9 VBUS input. The IRQ posts TinyUSB events, no Console or FatFS.
- src/application/tasks/usb_task.cc: persistent TUsbTask, profile selection, USB event processing and cable lifecycle. No self-delete. Disconnect distinguished from bus reset/suspend.
- src/application/usb/usb_device.cc: TinyUSB lifecycle and dispatch in USB task context.
- src/application/usb/descriptors.c: device/configuration/string descriptors.
- src/application/usb/cdc_console.cc: existing TConsoleTask::SetIo/RxSend/RxQueueRecv adapter. The RX feeder isolates potentially blocking Console input from USB audio. Bounded TX ring (2048 bytes); output may drop if the host is not draining it. Parser, commands and setters unchanged.
- src/application/usb/usb_audio.cc: temporary synthetic source and sink only. Capture generates triangle tones (L 1 kHz, R 500 Hz); playback consumes samples without routing them to the codec. Fixed feedback is 48 samples per USB frame, not derived from audio clocks. Debug counters track frames and bad packets. No physical input/output audio and no ASRC.
- src/application/usb/usb_storage.cc: SCSI callbacks on the existing DataFlash block API. Same drive 1 / 8184 sectors of 512 bytes, not microSD. Partial sectors are handled with read-modify-write.
- src/libstorage/storage.cc and eeprom.cc: claim the internal volume exclusively before export, unmount FatFS, reject local disk/EEPROM access while exported; suppress UI/MIDI changes and preserve existing MSC mute/reset-on-unplug behavior. Eject stops access, ownership remains until reset. Existing DataFlash driver still waits for flash ready.

## First hardware verification (not yet performed)

1. Build, inspect MAP/heap/stack usage, and flash MCU with the same matching DSP image as before. Check startup without USB and the legacy menu.
2. Connect Audio + Serial. Check enumeration of COM and playback/capture on Windows; on Linux inspect lsusb -v and arecord/aplay -l. On macOS inspect Audio MIDI Setup. Check that CDC works without notification, that commands and replies retain their original format, and that menu changes notify the host.
3. Record stereo 48 kHz PCM16. Expect 1 kHz left and 500 Hz right; play back a file concurrently while checking receivedFrames/capturedFrames/badPackets in the debugger. No analog playback is expected.
4. Exercise repeated open/close of streaming interfaces, reset, suspend/resume and repeated unplug/replug with CDC traffic. Inspect USB task stack and missed packets.
5. Back up presets before MSC testing. Check capacity/read first, then file write/read-back, safe eject and cable removal. Verify reset/remount and no local writes during export. Do not format or write the only copy of preset data.

Full target build, host OS compatibility, endpoint FIFO allocation and hardware streaming remain unverified. Next stage: connect an explicitly defined audio data path only after these USB tests succeed.
