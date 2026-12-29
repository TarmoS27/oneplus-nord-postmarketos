# Camera experiment

The kernel has Qualcomm's Android camera drivers, which no normal Linux camera program can use. So a small program,
`foto.c`, runs OnePlus' own Android camera library inside a chroot and saves one PNG. It supports the rear IMX586
(4000×3000) and the front IMX616 (3280×2464).

This is for developers. It is **not** set up by `install.sh`, and the last test photo was completely black for unknown reasons.
Earlier ones, taken with 30 warm-up frames instead of 20, were fine except in a dark room. The number is in `avicii-pildista`.

| File | Purpose |
|---|---|
| `ehita-juur.sh` | builds the Android root directory on a PC from a generic Android system image (we used phh's GSI v416, vanilla) and your phone's `vendor` and `odm` files |
| `build-camera.sh` | compiles the two helpers against that directory |
| `props.c` | replaces Android's property service and the SELinux check, so Android's `init` is not needed |
| `foto.c` | takes the photo |
| `ld.config.txt` | library search rules → `/linkerconfig/` in the chroot |
| `camxoverridesettings.txt` | verbose logging → `/vendor/etc/camera/` in the chroot |
| `avicii-pildista`, `avicii-kaamera` | command and menu launcher; replace `@USER@` with your user name |

What the chroot in `/var/lib/avicii-android/juur` needs besides the files above:

1. `libavicii-props.so` in `/system/lib64`, `avicii-foto` in `/vendor/bin`.
2. `/data/avicii-props.txt`: the lines of all `build.prop` files, the `androidboot.*` kernel arguments as `ro.boot.*`, and
   `ro.hardware=qcom`, `ro.board.platform=lito`, `ro.property_service.version=2`. It must be writable.
3. `CAMERA_ICP.elf` copied to `/lib/firmware` **inside** the chroot, and a link `/system_ext` → `/system/system_ext`.
4. `/apex/apex-info-list.xml` listing the apex directories.
5. `/vendor/etc/vintf/manifest/vendor.qti.hardware.display.composer-service.xml` moved away, otherwise the camera waits forever.
6. A **copy** of your own camera calibration directories from `persist` in `/mnt/vendor/persist`. The camera library tries to write
   there, so never mount the real partition in the chroot.

Known limits: hardware JPEG fails (errors 3 and 4), preview reaches about 2 frames per second, one photo takes about 20 seconds.
