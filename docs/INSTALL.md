# Installation

You need a OnePlus Nord AC2003 with an unlocked bootloader, a Linux PC, a USB cable, and patience.
Other Nord variants (AC2001, for example) were not tested.

**How far this was tested.** The services come from a working phone. Rebuilding the programs in `src/`, hexagonrpcd and the
camera helpers from this repository gave files identical to the ones on that phone. Afterwards the
comments and messages were translated from Estonian to English; that version has not run on a phone yet. `install.sh` was tested in an empty
directory, not on a freshly installed phone. The three modem programs also build, but the rebuilt `tqftpserv` is not byte-identical and
was not run on the phone. Expect to fix small things, and please report them.

## 1. Back up

Save your own data, then keep copies of at least `boot_a`, `boot_b`, `dtbo_a`, `dtbo_b`, `persist`, `modemst1`, `modemst2`,
`fsg` and `fsc` on your PC. Keep a stock OxygenOS package for your exact model too.

## 2. Kernel and base system

Our changes are a patch on top of [sreeshankark/postmarket-avicii](https://github.com/sreeshankark/postmarket-avicii):

```sh
git clone https://github.com/sreeshankark/postmarket-avicii
cd postmarket-avicii
git checkout e0eaf1d
git apply /path/to/this/repo/kernel/postmarket-avicii.patch
```

Git prints whitespace warnings here; they are harmless. Then follow that project's README to copy both packages into pmaports.
In `pmbootstrap init` choose device `oneplus-avicii`, interface `phosh` and **OpenRC, not systemd**. Build with:

```sh
pmbootstrap build --arch aarch64 --force linux-oneplus-avicii
```

The patch turns on the options postmarketOS needs plus Bluetooth (`BT_HCIVHCI`, `RFCOMM`, `BNEP`, `HIDP`), selects the
`vendor/20801/lito` device tree, and adds log messages to the Wi-Fi and IPA drivers. The messages are only for debugging.

Our notes on the very first flashing are incomplete, so use the upstream README and the
[postmarketOS wiki](https://wiki.postmarketos.org) for that step.

### The ramdisk trap

This kernel cannot unpack a **zstd** ramdisk. The phone then hangs before USB comes up. The ramdisk must be **gzip**.
To put a new kernel into a boot image that already works on your phone, keeping its ramdisk and settings:

```sh
python3 kernel/swap-kernel.py working-boot.img new-Image-dtb new-boot.img
fastboot boot new-boot.img      # temporary, nothing is written
```

If the phone hangs, hold the power button to restart; it returns to the old kernel. Flash only after a successful test.

## 3. Build the programs

| What | Where to build | Command |
|---|---|---|
| Bluetooth bridge and three small libraries | on the phone: `apk add build-base linux-headers` | `make -C src` |
| hexagonrpcd (sensors) | on the phone, also needs `git` | `sh build/build-hexagonrpcd.sh` |
| qrtr-ns, pd-mapper, tqftpserv | Debian/Ubuntu PC | `sh build/build-modem-tools.sh` |

All results go to `build/out/`. Copy that directory and the rest of the repository to the phone. The phone has no Wi-Fi yet,
so use the USB network: the phone is `172.16.42.1`.

We cross-compiled the first two on a PC with clang 23; building on the phone should work but is untested.

## 4. Packages and firmware

```sh
sudo apk add qrtr rmtfs qmi-utils hexagonrpcd libssc iio-sensor-proxy geoclue bluez alsa-utils \
  python3 py3-gobject3 iptables-legacy
```

Now copy the files listed in [FIRMWARE.md](FIRMWARE.md). Wi-Fi, sound, Bluetooth and sensors will not start without them.

## 5. Install the services

Look first, then do it:

```sh
sh install.sh --user YOURNAME
sudo sh install.sh --user YOURNAME --apply
sudo reboot
```

The installer stops if a program is missing. It copies every file it replaces to `/var/lib/avicii-backup/<date>/`.

Security changes you should know about:

- Members of `wheel` may restart, power off and read the sensors without a password (polkit cannot find the session on this kernel).
- Image loading runs without its sandbox (`GLYCIN_DISABLE_SANDBOX`), because the sandbox crashes on kernel 4.19.
- The firewall allows incoming SSH only over USB and from local networks.
- Wi-Fi location sends nearby network names to BeaconDB when an app asks for your location. Remove
  `/etc/geoclue/conf.d/90-avicii.conf` if you do not want that.

## 6. GPU desktop (optional)

Without this step Phosh draws on the CPU, which works but is slow. Download the Mesa 26.3.2 source and configure it with the
options in `build/mesa-setup.sh` and `build/mesa-cross.ini`. Both contain paths from our build box (`/w/...`); change them.
Install the result to `/opt/avicii-mesa` on the phone. Then, as your normal user:

```sh
touch ~/.config/avicii-gpu-proov   # one 120-second trial at the next login
touch ~/.config/avicii-gpu         # permanent
rm ~/.config/avicii-gpu            # back to the CPU
```

If a GPU start fails, the next login uses the CPU again by itself. To allow another try, delete `~/.cache/avicii-gpu-pooleli`.

## Updating

Run `sudo /usr/local/sbin/avicii-uuenda` instead of a plain `apk upgrade`. It makes a backup, shows the list, asks you to
type `YES` and checks the result.

## When something does not start

Logs are in `/var/log/avicii-*.log`. Wi-Fi, sound, Bluetooth and power saving each have a crash lock: if the phone crashed
during their start, they stay off next time. After finding the cause, remove the lock and restart:

```sh
sudo rm /var/lib/avicii-wifi/pooleli    # or avicii-heli, avicii-bt, avicii-aku
```

## Undo

Copy the files back from `/var/lib/avicii-backup/<date>/` and disable the services with `rc-update del NAME default`
(or `boot` for `avicii-qrtr`, `avicii-pd-mapper`, `avicii-rmtfs`, `avicii-tqftp` and `avicii-modem`).
