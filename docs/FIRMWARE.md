# Firmware from your own phone

None of these files are in this repository. Take them from your own phone or from the OxygenOS package for your exact model.
We used OxygenOS 12 F.23. Paths in the "Source" column are inside the `vendor` and `odm` images.

| Needed for | Files | Source | Goes to |
|---|---|---|---|
| Modem, Wi-Fi | `modem.*`, `wlanmdsp.mbn`, `*.jsn`, `bdwlan*` | `modem` partition, `image/` | `/lib/firmware/` |
| Wi-Fi | `ipa_fws.*` | `vendor/firmware/` | `/lib/firmware/` |
| Wi-Fi | `WCNSS_qcom_cfg.ini` | `vendor/etc/wifi/` | `/lib/firmware/wlan/qca_cld/` |
| Wi-Fi address | `wlan_mac.bin` | `persist` (read-only) | `/lib/firmware/wlan/qca_cld/`, mode 600 |
| Sound, sensors | `adsp.*` | `modem` partition, `image/` | `/lib/firmware/` |
| Speaker | `tfa98xx.cnt` | `odm/firmware/` | `/lib/firmware/` |
| GPU | `a620_zap.*`, `a650_gmu.bin`, `a650_sqe.fw` | `vendor/firmware/` | `/lib/firmware/` |
| Bluetooth | `crbtfw32.tlv` | `bluetooth` firmware image | `/usr/local/lib/avicii-bt/` |
| Bluetooth | `crnv32.bin`, `crnv32u.bin` | Bluetooth firmware, `odm/etc/bt/` | `/usr/local/lib/avicii-bt/` |

The service `avicii-tqftp` mounts `modem_b` read-only at `/vendor/firmware_mnt`. If your phone runs from slot `a`, change
`modem_b` in `/etc/init.d/avicii-tqftp`.

## Wi-Fi calibration

`avicii-wifi-start` reads `regdb.bin` and `bdwlanu.bin` from your `persist` partition and stops if their SHA-256 sums differ from
the ones on our phone. That is on purpose. If the log says `STOPPED: regdb.bin` or `STOPPED: bdwlanu.bin`, make sure the files are
your phone's own originals, then put their sums into `/usr/local/sbin/avicii-wifi-start`.

## Sensors

The sensor files live in `/var/lib/avicii-andurid`. The sensor chip writes to this directory, which is why it gets a copy and
never the real `persist`:

```
/var/lib/avicii-andurid/
├── acdb/                      empty
├── dsp/adsp/                  the libraries from vendor/lib/rfsa/adsp
├── socinfo -> /sys/devices/soc0
└── sensors/
    ├── config/                vendor/etc/sensors/config/*.json
    ├── registry/              everything in persist/sensors/registry
    └── sns_reg.conf           vendor/etc/sensors/sns_reg_config
```

To copy the registry without writing to `persist`:

```sh
sudo mkdir -p /run/avicii-persist /var/lib/avicii-andurid/sensors/registry
sudo mount -t ext4 -o ro,noload /dev/disk/by-partlabel/persist /run/avicii-persist
sudo cp -a /run/avicii-persist/sensors/registry/. /var/lib/avicii-andurid/sensors/registry/
sudo umount /run/avicii-persist
sudo chown -R fastrpc:fastrpc /var/lib/avicii-andurid
```

**Do not publish** anything from `persist`.
