# Notes and lessons

## What the files do

Many names and all comments are in Estonian. In logs, `VALMIS` means done, `VIGA` error, `PEATUS` stopped and
`BLOKEERITUD` blocked by the crash lock.

| Name | Meaning | Job |
|---|---|---|
| `avicii-qrtr`, `-pd-mapper`, `-rmtfs`, `-tqftp`, `-modem`, `-modem-online` | | bring up the modem, which also runs the Wi-Fi firmware |
| `avicii-wifi` | | IPA, then calibration upload, then Wi-Fi on |
| `avicii-bt` | | Bluetooth firmware upload and UART to `/dev/vhci` bridge |
| `avicii-heli` | sound | starts the audio chip, sets speaker and microphone paths |
| `avicii-andurid` | sensors | serves files to the sensor chip |
| `avicii-puude` | touch | tells the touch driver that the screen is on |
| `avicii-riist` | hardware | vibration and torch |
| `avicii-aku` | battery | CPU governor and idle states |
| `avicii-gps` | | modem location to an NMEA socket for geoclue |
| `avicii-tulemyyr` | firewall | iptables rules |
| `avicii-aratus` | wake | wakes the screen on a key press |
| `avicii-liugur` | slider | alert slider: ring, vibrate, silent |
| `avicii-helinupud` | volume keys | |
| `avicii-seanss` | session | makes Phosh's Restart and Power Off work |
| `avicii-uuenda` | update | safe system update |

## Traps

- **Wi-Fi order matters.** IPA firmware must be loaded before Wi-Fi is switched on. Otherwise the two drivers disagree about
  the SMMU and Wi-Fi fails with `-14`. Order: `echo 1 > /dev/ipa`, `avicii-cnss-live.py` until `FW_READY`, then `ON` to `/dev/wlan`.
- **IPA can panic the kernel** if the modem does not answer. Hence the crash locks.
- **No network for normal users.** The kernel has `ANDROID_PARANOID_NETWORK`: only group 3003 may open sockets. `chronyd` drops its
  extra groups, so 3003 must be its primary group or the clock never syncs.
- **Black screen after login.** Two causes: glycin's sandbox does not work on 4.19, and 4.19 lacks `faccessat2`, which makes GLib think
  files do not exist. The fixes are `GLYCIN_DISABLE_SANDBOX` and `libavicii-faccess.so`. Keep both in the greeter and the session.
- **Background flashes through while scrolling on the GPU.** Frames were shown before they were finished. `libavicii-glfinish.so`,
  loaded only into phoc, fixes it. `PHOC_DEBUG=damage-whole` also hides it but raised idle power from about 154 to 414 mA.
  `WLR_DRM_NO_ATOMIC=1` froze phoc.
- **Vibration:** use only the motor's `cont` mode. `activate` and RTP waveforms hang in the driver.
- **Torch:** never use the `flash_*` LEDs for a steady light. The service uses `torch_0/1` with limited current.
- **Accelerometer** is mounted 180° rotated, see `71-avicii-andurid.rules`.
- **No nftables** in this kernel; use `iptables-legacy`.
- **The clock chip is write-protected.** `chrony`'s `rtcsync` fills the log every second; comment it out.
- **`localsearch`** (file indexer) left about 28,000 zombie processes. We disabled it for the user.
- **phoc wants the exact refresh rate:** the 90 Hz mode is written `1080x2400@48.644Hz` here.
- **`apk` overwrites the Phosh session file** on updates; the commit hook puts it back.

## Open problems

- GPU rendering for apps, not only the compositor
- Suspend: s2idle works without desktop, Wi-Fi and Bluetooth; deep sleep returns at once; phoc crashes on wake-up
- GPS: the modem rejects the last part of the XTRA assistance file and refuses injected time
- Camera: hardware JPEG, preview, a real camera app
- Bluetooth: the factory address was not found in `persist`
