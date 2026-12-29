# Handoff — feature/usb-audio

- Base: feature/ir-control at 54d5a17. SHARC pair unchanged: feature/ir-fira. TinyUSB 0.18.0 vendored in src/libusb with SDK libc/CMSIS/AHB/FS/VBUS adaptations.
- Owner confirmed previous Audio+Serial enumeration on macOS and Ubuntu. Linux snd-usb-audio bound but cdc_acm probe returned -22 because notification endpoint was absent. The approved interim design is three exclusive UsbMenu modes: Serial port (FF00:0009, standard CDC notification), Usb drive (FF00:000A, exclusive DataFlash MSC), USB Audio (FF00:000B, async UAC2 capture/playback with explicit feedback).
- LegacyModulesMenu and SB4 Down/SB5 Up unchanged. Serial/Audio return to regular UI; MSC remains on its dedicated screen and resets on unplug. Console API unchanged. No I2S/DSP integration; Audio retains synthetic stereo PCM16/48 kHz source and sink.
- Next: build with sibling SDK_embedded, verify all three profiles on the board, especially Linux cdc_acm and Pangaea Desktop discovery/command exchange. New profiles not yet qualified. See [USB stage 1](docs/usb-audio.md).
- Research Adaptive Playback + ASRC for future CDC+Audio composite in [ROADMAP](ROADMAP.md); do not implement or connect I2S without approval.
