# IR 4096 — MONO / DEV_BOARD

Use paired SHARC feature/ir-fira, normal Release with runtime NAM support (no baked NAM fixture). Build the corresponding LDR and STM32 as described in [DSP control](dsp-control.md).

Copy standard RIFF/WAVE PCM24 little-endian mono 48000 Hz files into /IMPULSE. The parser checks format, size, padding and actual read counts; extra chunks are supported. Short IRs are zero-padded; longer IRs are truncated to 4096 samples. No resampling or normalization. DEV_BOARD nominal sample rate differs slightly from 48 kHz, as in NAM.

On the main screen with current preset selected, Up (SB2 on DEV_BOARD) opens the IR menu. Browser selects the impulse; confirm with encoder, wait for activation. Scrolling does not audition or alter the active IR. NAM remains on SB5/Down. IR menu exposes On, Volume, Pan. Only one IR, irrespective of legacy cabinet-type setting. STEREO retains its legacy implementation.

Raw commands (same values as legacy): ir_on 0/1; ir_v1 0..127; ir_p1 0..127. Defaults off, volume 127, pan 63. SHARC applies squared volume and piecewise linear pan. Input L after optional NAM, output both channels. A successful image activation enables IR. Bad file, CRC or aborted transmission before activation leaves the old IR playing. Activation error is reported; actual hardware fault falls back to dry. After DSP reboot select the IR again; no automatic preset/image upload.

FileSystemTask owns the WAV buffer and sends one bulk request at a time through the existing TSharcTask command/response queue. NAM and IR share frame geometry, not lifecycle state. Only TSharcTask accesses SPI. IR UI uses the existing blocking browser response; the display shows loading while waiting. No live preview or changes to preset persistence. See SHARC docs/ir-fira.md for one-block latency and hardware diagnostics.

Host suite: sh tests/dsp/run.sh with the two paired feature branches side by side. Added PCM24 WAV and live NAM+IR transport checks. Test on hardware with h[0] and h[4095], volume 0/127, pan 0/63/127, off/on, invalid file, consecutive activations and NAM+IR together. Confirm zero FIRA misses and Audio ISR deadlines. No target build or hardware qualification has yet been confirmed.
