# USB — stage 1

Current stage integrated in dev. The USB implementation does not change the paired DSP3 protocol, codec/I2S initialization or DSP algorithms. The main preset screen opens A2FullModulesMenu on MONO/DEV_BOARD and LegacyModulesMenu on STEREO; DEV_BOARD SB4 = Down, SB5 = Up.

## Stack and build

TinyUSB 0.18.0 (86ad6e56c1700e85f1c5678607a762cfe3aa2f47), MIT, vendored device-only subset in [src/libusb](../src/libusb/README.md). No Cube/HAL migration, no submodule, no C-source include wrappers. The existing SDK_embedded/FreeRTOS build compiles the actual selected TinyUSB device, class and Synopsys DWC2 sources directly.

    make -C src MODIFICATION=DEV_BOARD

Use a clean build after the migration (old wrapper objects must not survive). Host descriptor and C++ compatibility tests: sh tests/usb/run.sh (host C and C++ compilers).

## Profiles

UsbMenu selects one of three mutually exclusive devices before USB attachment. All three classes remain compiled into TinyUSB, but the selected descriptor and service path expose only one class. The menu preserves legacy CDC/MSC IDs and uses sentence case: `Serial port`, `USB drive`, `USB audio`, `Autoconnect after:`. USB audio is on row 2. Serial is the initial automatic selection; moving the encoder cancels the existing countdown. Serial and Audio return to the regular UI; MSC retains its dedicated screen and exclusive DataFlash/reset-on-unplug behavior.

| Profile/class | Interface | Endpoint | Format |
|---|---:|---|---|
| Serial CDC control | 0 | IN 82 notification, EP0 | Interrupt 16 B; ACM requests |
| Serial CDC data | 1 | OUT 01 / IN 81 | bulk 64 B |
| UAC2 control | 0 | EP0 only | fixed internal 48 kHz clock |
| UAC2 playback | 1 | OUT 02 / IN 83 feedback | async ISO PCM16 stereo, max 196 B; 16.16 feedback 4 B |
| UAC2 capture | 2 | IN 82 | async ISO PCM16 stereo, max 196 B |
| MSC | 0 | OUT 01 / IN 81 | BOT/SCSI, bulk 64 B |

Audio streaming interfaces use alternate setting 0 (idle) and 1 (streaming). Development identities: FF00:0009 (Serial, bcdDevice 1.01 to mark the changed configuration), FF00:000A (MSC), FF00:000B (Audio). PangaeaApps main discovers OS serial ports through QSerialPortInfo and already accepts FF00:0009 (also 0483:A24B and 0483:5740). Separate identities prevent Audio/MSC from being mistaken for editor ports; these are not newly assigned production VID/PIDs. Serial string comes from MCU UID.

The earlier CDC+UAC2 composite with no notification enumerated on macOS and Ubuntu on the owner's board. macOS showed both classes; Linux bound snd-usb-audio but rejected CDC (cdc_acm probe -22, control interface bNumEndpoints=0). This is a class-driver requirement, not a permission problem. Restore the upstream TinyUSB TUD_CDC_DESCRIPTOR with notification. Do not change the editor or rely on Linux quirks. The three-profile solution is the approved interim design; Adaptive Playback/ASRC research is recorded in [ROADMAP](../ROADMAP.md).

## Source ownership

- src/include/usb_layout.h, tusb_config.h: one endpoint/layout and stack configuration.
- src/application/periphery/usb_hw.cc: OTG FS clocks, PA11/PA12, IRQ, PA9 VBUS input. The IRQ posts TinyUSB events, no Console or FatFS. The DWC2 STM32F4 port reads the actual AHB frequency through the existing StdPeriph `RCC_GetClocksFreq` API for turnaround timing and remote wakeup. It does not depend on the absent CMSIS SystemCoreClock object. The board enables only OTG FS, completes RCC clock enable/reset with readback and DSB, and the STM32F4 DWC2 table always maps rhport 0 to FS (0x50000000, OTG_FS_IRQn), independent of older SDK FS base-macro availability. The Synopsys ID check remains enabled.
- src/application/tasks/usb_task.cc: persistent TUsbTask, profile selection, USB event processing and cable lifecycle. No self-delete. Disconnect distinguished from bus reset/suspend.
- src/application/usb/usb_device.cc: TinyUSB lifecycle and dispatch in USB task context.
- src/application/usb/descriptors.c: device/configuration/string descriptors.
- src/application/usb/cdc_console.cc: existing TConsoleTask::SetIo/RxSend/RxQueueRecv adapter. The RX feeder isolates potentially blocking Console input from USB audio. Bounded TX ring (2048 bytes); output may drop if the host is not draining it. Parser, commands and setters unchanged.
- src/application/usb/usb_audio.cc: temporary synthetic source and sink only. Capture generates triangle tones (L 1 kHz, R 500 Hz); playback consumes samples without routing them to the codec. Fixed feedback is 48 samples per USB frame, not derived from audio clocks. Debug counters track frames and bad packets. No physical input/output audio and no ASRC.
- src/application/usb/usb_storage.cc: SCSI callbacks on the existing DataFlash block API. Same drive 1 / 8184 sectors of 512 bytes, not microSD. Partial sectors are handled with read-modify-write.
- src/libstorage/storage.cc and eeprom.cc: claim the internal volume exclusively before export, unmount FatFS, reject local disk/EEPROM access while exported; suppress UI/MIDI changes and preserve existing MSC mute/reset-on-unplug behavior. Eject stops access, ownership remains until reset. Existing DataFlash driver still waits for flash ready.

## Hardware verification of the three-profile version (pending)

1. Build, inspect MAP/heap/stack usage, and flash MCU with the same matching DSP image as before. Check startup without USB and the legacy menu.
2. Connect Serial port. Check COM/ttyACM and Pangaea Desktop discovery on Linux/macOS/Windows. On Linux verify lsusb -d ff00:0009, cdc_acm binding and udevadm VID/PID on the new port (not the J-Link). Verify commands/replies and menu notifications. Unplug, select USB audio, verify lsusb -d ff00:000b and arecord/aplay -l or Audio MIDI Setup. No serial port should be exported in Audio mode.
3. Record stereo 48 kHz PCM16. Expect 1 kHz left and 500 Hz right; play back a file concurrently while checking receivedFrames/capturedFrames/badPackets in the debugger. No analog playback is expected.
4. Exercise repeated open/close of audio streaming interfaces, reset, suspend/resume and repeated unplug/replug between all three profiles. Exercise CDC traffic in Serial mode. Inspect USB task stack and missed packets.
5. Back up presets before MSC testing. Check capacity/read first, then file write/read-back, safe eject and cable removal. Verify reset/remount and no local writes during export. Do not format or write the only copy of preset data.

Target build and enumeration of the previous composite were confirmed by the owner; target build, class binding, endpoint FIFO allocation and hardware streaming of the new separate profiles remain unverified. Next stage: connect an explicitly defined audio data path only after these USB tests succeed.

## CDC API and SDK integration

The application uses `usb/tinyusb_sdk.h` in C++ code; it includes appdefs.h and selects kgp_sdk_libc::memcpy/memset/strlen in the TinyUSB inline helpers. TinyUSB's own .c files and descriptors remain C, using the C ABI, with SDK libc wrappers supplied by main.cc (__KLIBC_WRAPS_IMPL__). The project does not patch the sibling SDK. See [local modifications](../src/libusb/README.md).

The selected profile is passed from UsbMenu to TUsbTask::start. In TUsbTask::Code, Usb::start(Serial) creates the CDC RX queue/feeder, resets buffers, configures OTG hardware and calls `tusb_init(0, &init)` (device, full speed). The CDC class is configured by CFG_TUD_CDC=1 and the descriptor of interfaces 0/1; no separate class initialization is required. After stack initialization, Usb::installConsole() registers the existing readline_io_t callbacks with ConsoleTask->SetIo and resumes ConsoleTask. Usb::service() calls tud_task_ext(0,false), serialService() in Serial mode or audioService() in Audio mode, then waits at most one tick on the event semaphore.

The application should keep using console_printf (existing text/notification API). For raw nonblocking data, Usb::serialWrite(data, size) returns bytes accepted into the 2048-byte TX ring, not bytes delivered to the host. It may return a short count on overflow/disconnect. TUsbTask::SendDataCDC is the legacy void wrapper. In the USB task only, serialService checks tud_cdc_ready and tud_cdc_write_available, copies up to 64 bytes out of the ring, calls tud_cdc_write and advances tail by the returned byte count; tud_cdc_write_flush submits pending bytes. Console RX: tud_cdc_available/tud_cdc_read → RX queue → feeder → ConsoleTask->RxSend. Commands and setters unchanged. Do not call TinyUSB CDC functions from arbitrary UI/ISR tasks or block the USB task waiting for Console. tud_cdc_ready is configuration/suspend readiness, not proof the host application is reading; tud_cdc_connected additionally tests DTR. The current backend does not require DTR.

### Early DWC2 initialization fault

If a HardFault occurs in check_dwc2() on the first GSNPSID read (offset 0x40), inspect the faulting instruction/address, SCB CFSR/HFSR/BFAR (BFAR only valid with BFARVALID), RCC AHB2ENR and AHB2RSTR bit 7, and the controller pointer (expected 0x50000000). GSNPSID normally has a supported Synopsys ID in its upper 16 bits. Do not bypass check_dwc2 to hide an invalid core address or clock. The exact SDK header definitions and register values on the target were not available when the FS-only mapping was introduced; hardware validation is required.

### Enumeration on STM32F405

The owner confirmed the previous HardFault disappeared and USB task reaches service, but macOS/Ubuntu do not show audio or a Pangaea Desktop serial device. The old ST library disabled hardware VBUS sensing (VBUS_SENSING_ENABLED was not defined), using GCCFG.NOVBUSSENS and a 50 ms mode-switch delay. TinyUSB's generic GOTGCTL override is not the F405 mechanism. The F4 DCD now enables the FS PHY, sets NOVBUSSENS (bit 21), clears hardware VBUS sensing bits 18/19, forces peripheral mode, waits 50 ms and checks CMOD before writing DCFG and attaching. Cable presence is still enforced through PA9 by the application; no change to the USB class descriptors or endpoint map. The owner subsequently confirmed enumeration on macOS and Ubuntu. Linux rejected the notification-less CDC, as described above; the F405 hardware initialization is retained.

First check Ubuntu `lsusb -d ff00:0009` (Serial), `lsusb -d ff00:000b` (Audio), and `sudo dmesg -w` during attach. If present, check `ls /dev/ttyACM*` in Serial mode and `arecord -l` in Audio mode. If absent, debug OTG_FS_IRQHandler and tud_descriptor_device_cb; inspect GCCFG (0x50000038), GOTGCTL (0x50000000), GINTSTS (0x50000014) and DCTL (0x50000804). In particular GCCFG bits 16/21 must be set, GOTGCTL.BSESVLD must be valid, CMOD must be zero and DCTL.SDIS must be clear after attach. Do not diagnose CDC notification compatibility until enumeration is established.
