# postmarketOS on the OnePlus Nord (avicii)

Phosh on the first OnePlus Nord (AC2003, codename `avicii`, Snapdragon 765G), using the downstream LineageOS 4.19 kernel.
This repository holds the services, patches and notes that turn a booting system into one with working Wi-Fi, sound,
Bluetooth, GPU desktop, sensors and more.

*Eesti keeles: vaata [lühikokkuvõtet allpool](#eesti-keeles).*

> **Status: experimental.** Everything here was developed on one single phone. The programs and the installer have been
> tested as described in [docs/INSTALL.md](docs/INSTALL.md), but nobody has yet repeated the whole installation on a second,
> clean phone. You can lose your data or end up with a phone that does not boot. Make backups first.

## What works

| Feature | State | Notes |
|---|---|---|
| Display, touch, Phosh | works | on-screen keyboard, auto-rotation, automatic brightness |
| GPU desktop, 90 Hz | works | own Mesa build (Zink + Turnip on KGSL), only the compositor; apps still draw on the CPU |
| Wi-Fi 2.4 / 5 GHz | works | starts by itself after boot |
| Bluetooth | works | headphones tested; uses the chip's default address |
| Speaker, microphone | works | |
| Sensors | works | accelerometer, light, proximity |
| Vibration, torch, volume keys, alert slider | works | |
| Location | partly | Wi-Fi location works; GPS talks to the modem but had no fix in our tests |
| Camera | experiment | single photos from the rear and front camera through the Android driver; no preview, some photos were black |
| Calls, SMS, mobile data | untested | no SIM was used |
| Wired headphones | untested | |
| Suspend | off on purpose | light sleep saved little and the desktop crashed on wake-up |
| NFC | no | kernel has no driver for this chip |
| Fingerprint reader | no | needs Android's closed secure environment |

Idle power with the screen on was about 160 mA.

## Where to start

1. [docs/INSTALL.md](docs/INSTALL.md): build the kernel and programs, install the services, undo it
2. [docs/FIRMWARE.md](docs/FIRMWARE.md): files you must take from **your own** phone (not included here)
3. [docs/NOTES.md](docs/NOTES.md): what we learned, traps, and what the oddly named files do
4. [docs/CAMERA.md](docs/CAMERA.md): the camera experiment

## Safety rules

- Unlocking the bootloader erases the phone.
- Try every kernel with `fastboot boot` first. Flash it only after it has started properly.
- Never write to `persist`, `modemst1`, `modemst2`, `fsg` or `fsc`. They hold data unique to your phone (radio calibration, IMEI).
  The scripts here only mount `persist` read-only.
- Never use calibration files from another phone, and do not publish yours.

## Not included

OnePlus and Qualcomm firmware, Android libraries, boot images and calibration data are not here, because they are not
ours to share or are unique to one phone.

## Credits and licences

- Kernel: [LineageOS android_kernel_oneplus_sm7250](https://github.com/LineageOS/android_kernel_oneplus_sm7250)
- First port and packaging: [sreeshankark/postmarket-avicii](https://github.com/sreeshankark/postmarket-avicii)
- [qrtr](https://github.com/andersson/qrtr), [pd-mapper](https://github.com/andersson/pd-mapper),
  [tqftpserv](https://github.com/andersson/tqftpserv), [hexagonrpc](https://github.com/linux-msm/hexagonrpc),
  [Mesa](https://www.mesa3d.org), [postmarketOS](https://postmarketos.org)

Our own files are under the [MIT licence](LICENSE). Patches follow the licence of the project they change: the kernel
patches GPL-2.0, `hexagonrpc.patch` GPL-3.0, `pd-mapper.patch` and `tqftpserv.patch` BSD-3-Clause.

Most of the work was done with the help of AI coding assistants, tested on the real phone by its owner.
This is not an official postmarketOS or OnePlus project.

## Eesti keeles

Siin on kõik, mis on vajalik, et OnePlus Nordis (AC2003) töötaks Androidi asemel Linux ehk postmarketOS koos Phoshi
töölauaga.

- **Töötab:** ekraan 90 Hz, puude, klaviatuur, Wi-Fi, Bluetooth, kõlar, mikrofon, andurid, vibratsioon, taskulamp,
  helinupud ja hääletu-lüliti.
- **Osaliselt:** asukoht (Wi-Fi järgi töötab, GPS ei ole veel asukohta leidnud) ja kaamera (ainult üksikud fotod).
- **Proovimata:** kõned, SMS, mobiilne internet ja juhtmega kõrvaklapid.
- **Ei tööta:** NFC ja sõrmejäljelugeja. Unerežiim on teadlikult välja jäetud.

Tegu on katseprojektiga, mida on proovitud ainult ühes telefonis. Paigaldamine võib telefoni andmed kustutada või jätta
telefoni käivitumata, seega tee enne varukoopia. Püsivara ja kalibratsioonifaile siin ei ole: need tuleb võtta omaenda
telefonist. Juhend on inglise keeles failis [docs/INSTALL.md](docs/INSTALL.md).
