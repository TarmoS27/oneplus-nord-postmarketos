/* avicii-bt: Bluetooth for the OnePlus Nord (WCN3991). Power via /dev/btpower, firmware over UART, bridge to /dev/vhci.
 * Usage: avicii-bt --proov DIR            (trial: power, firmware, reset, power off)
 *          avicii-bt DIR [address file]     (keeps running as the bridge) */
#define _GNU_SOURCE
#include <asm/ioctls.h>
#include <asm/termbits.h>
#include <dirent.h>
#include <errno.h>
#include <linux/rfkill.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#ifndef TIOCPMGET
#define TIOCPMGET 0x544D
#define TIOCPMPUT 0x544E
#endif
#define BT_CMD_PWR_CTRL 0xbfad
static int tty = -1, pwr = -1, vhci = -1; static volatile sig_atomic_t lopp;
static void logi(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); putchar('\n'); fflush(stdout); }
static void ms(int n) { struct timespec t = {n / 1000, (n % 1000) * 1000000L}; nanosleep(&t, NULL); }
static void maha(void) {
    if (vhci >= 0) close(vhci);
    if (tty >= 0) { ioctl(tty, TCFLSH, TCIOFLUSH); ioctl(tty, TIOCPMPUT); close(tty); }
    if (pwr >= 0) { int r = ioctl(pwr, BT_CMD_PWR_CTRL, 0); logi("power off: %d", r); close(pwr); }
}
static void surm(const char *m) { logi("ERROR: %s (%s)", m, strerror(errno)); maha(); exit(1); }
static void signaal(int s) { (void)s; lopp = 1; }
static void aegus(int s) { (void)s; static const char m[] = "ERROR: start took longer than 20 s\n"; if (write(1, m, sizeof m - 1)) {} _exit(1); }
static int voog = 1;  /* hardware flow control; off during the power pulses, otherwise sending waits for CTS */
static void kiirus(int b) {
    struct termios2 t; memset(&t, 0, sizeof t);
    t.c_cflag = CS8 | CREAD | CLOCAL | BOTHER | (voog ? CRTSCTS : 0); t.c_ispeed = t.c_ospeed = b; t.c_cc[VMIN] = 1;
    if (ioctl(tty, TCSETSW2, &t)) surm("baud rate");
}
static void rts(int on) { int b = TIOCM_RTS; if (ioctl(tty, on ? TIOCMBIS : TIOCMBIC, &b)) surm("RTS"); }
static void kirjuta(int fd, const uint8_t *p, int n) {
    while (n > 0) { int r = write(fd, p, n); if (r > 0) { p += r; n -= r; } else if (r < 0 && errno == EAGAIN) { struct pollfd f = {fd, POLLOUT, 0}; if (poll(&f, 1, 3000) <= 0) surm("write timeout"); } else if (r < 0 && errno == EINTR) continue; else surm("write"); }
}
static void pulss(uint8_t c) { rts(0); kirjuta(tty, &c, 1); ioctl(tty, TCSBRK, 1); ms(2); rts(1); }
/* Reads one complete H4 packet from the UART; returns its length, 0 = timeout */
static uint8_t rb[8192]; static int rn;
static int pakett(uint8_t *o, int cap, int to) {
    for (;;) {
        /* Power-save (IBS) bytes: FD = chip wants to send -> answer FC; FE = chip sleeps; FC = acknowledge. Our side stays awake. */
        while (rn && (rb[0] < 2 || rb[0] > 4)) { static int h; uint8_t c = rb[0], ack = 0xfc;
            memmove(rb, rb + 1, --rn);
            if (c == 0xfd) { if (write(tty, &ack, 1) != 1) logi("acknowledge was not sent"); }
            else if (c != 0xfe && c != 0xfc && h++ < 20) logi("skipped byte %02x", c); }
        int need = 0;
        if (rn >= 1) { int hl = rb[0] == 2 ? 5 : rb[0] == 3 ? 4 : 3; if (rn >= hl) need = hl + (rb[0] == 2 ? rb[3] | rb[4] << 8 : rb[0] == 3 ? rb[3] : rb[2]); }
        if (need > cap || need > (int)sizeof rb) { errno = EMSGSIZE; surm("bad packet"); }
        if (need && rn >= need) { memcpy(o, rb, need); rn -= need; memmove(rb, rb + need, rn);
            if (o[0] == 2 && o[1] == 0xdc && o[2] == 0x2e) continue;   /* chip debug log, not data */
            return need; }
        struct pollfd f = {tty, POLLIN, 0}; int r = poll(&f, 1, to); if (r == 0 || (r < 0 && errno == EINTR)) return 0;
        r = read(tty, rb + rn, sizeof rb - rn); if (r < 0 && errno != EAGAIN && errno != EINTR) surm("read"); if (r > 0) rn += r; if (r == 0) return 0;
    }
}
/* Sends a command and waits for Command Complete (e=0x0e, same opcode) or a vendor event (e=0xff) */
static int kask(uint16_t op, const uint8_t *d, int n, int e, uint8_t *o, int to) {
    uint8_t b[260] = {1, op & 255, op >> 8, n}; memcpy(b + 4, d, n); kirjuta(tty, b, n + 4);
    if (!e) return 0;
    for (;;) { int r = pakett(o, 300, to); if (!r) return 0;
        if (o[0] == 4 && o[1] == e && (e == 0xff || (r >= 7 && (o[4] | o[5] << 8) == op))) return r;
        /* WCN3991 answers vendor commands with Command Complete: 04 0e L n op op cresp rtype X data -> convert to VSE form */
        if (e == 0xff && o[0] == 4 && o[1] == 0x0e && r >= 7 && (o[4] | o[5] << 8) == op) {
            if (r < 8) { o[3] = o[6]; o[4] = 0; o[5] = o[6]; return 6; }
            o[3] = o[6]; o[4] = o[7]; if (r > 9) memmove(o + 5, o + 9, r - 9); else o[5] = 0; return r > 9 ? r - 4 : 6; }
        printf("other packet:"); for (int i = 0; i < r && i < 24; i++) printf(" %02x", o[i]); putchar('\n'); }
}
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint8_t *fail(const char *k, const char *n, int *len) {
    char p[512]; snprintf(p, sizeof p, "%s/%s", k, n); FILE *f = fopen(p, "rb"); if (!f) surm(p);
    static uint8_t b[2][400000]; static int i; uint8_t *r = b[i++ & 1]; *len = fread(r, 1, 400000, f); fclose(f); if (*len < 16) surm("file too short"); return r;
}
static void lae(const uint8_t *d, int n, int mode, const char *nimi) {
    uint8_t s[245], o[300]; int all = n;
    while (n > 0) { int k = n > 243 ? 243 : n; s[0] = 0x1e; s[1] = k; memcpy(s + 2, d, k); d += k; n -= k;
        int viimane = n == 0 || k < 243, e = (mode >= 2 && !viimane) ? 0 : 0xff;
        int r = kask(0xfc00, s, k + 2, e, o, 3000);
        if (e && !r) { if (mode >= 2 && viimane) { logi("no answer to last segment (allowed)"); break; } surm("chip did not answer the firmware upload"); }
        if (e && o[3] != 0) { logi("answer %02x %02x %02x", o[3], o[4], o[5]); surm("firmware was rejected"); }
    }
    logi("%s loaded, %d bytes", nimi, all);
}
/* Chip power switch (rfkill "bt_power"). Blocking it cuts the power, so the bridge has to end. */
static int lyliti(void) {
    DIR *d = opendir("/sys/class/rfkill"); struct dirent *e; int r = -1; if (!d) return -1;
    while ((e = readdir(d))) { char p[320], n[32] = ""; int i; if (sscanf(e->d_name, "rfkill%d", &i) != 1) continue;
        snprintf(p, sizeof p, "/sys/class/rfkill/%s/name", e->d_name); FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(n, sizeof n, f) && !strncmp(n, "bt_power", 8)) r = i; fclose(f); }
    closedir(d); return r;
}
int main(int c, char **v) {
    int proov = c > 1 && !strcmp(v[1], "--proov"); const char *k = v[1 + proov], *af = c > 2 + proov ? v[2 + proov] : NULL;
    if (c < 2 + proov) return 2;
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!proov && access("/dev/vhci", R_OK | W_OK)) surm("/dev/vhci is missing (kernel without support)");
    struct sigaction sa = {0}; sa.sa_handler = signaal; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    signal(SIGALRM, aegus); alarm(20);
    if ((pwr = open("/dev/btpower", O_RDWR | O_CLOEXEC)) < 0) surm("/dev/btpower");
    if (ioctl(pwr, BT_CMD_PWR_CTRL, 0) < 0) logi("power was already off");
    ms(500); if (ioctl(pwr, BT_CMD_PWR_CTRL, 1) < 0) surm("power on");
    logi("power is on");
    if ((tty = open("/dev/ttyHS0", O_RDWR | O_NOCTTY | O_CLOEXEC)) < 0) surm("/dev/ttyHS0");
    logi("clock hold: %d", ioctl(tty, TIOCPMGET));
    voog = 0; kiirus(2400); pulss(0xc0); ms(10); kiirus(115200); pulss(0xfc); ms(100);
    ioctl(tty, TIOCPMPUT); close(tty); if ((tty = open("/dev/ttyHS0", O_RDWR | O_NOCTTY | O_CLOEXEC)) < 0) surm("/dev/ttyHS0 again");
    voog = 1; ioctl(tty, TIOCPMGET); kiirus(115200); rts(1); ioctl(tty, TCFLSH, TCIOFLUSH);
    uint8_t o[300], q = 0x19; int r = 0;
    for (int i = 0; i < 3 && !r; i++) r = kask(0xfc00, &q, 1, 0xff, o, 1000);
    if (!r) surm("chip does not answer the version request");
    if (r < 17) { for (int i = 0; i < r; i++) printf("%02x ", o[i]); surm("short version answer"); }
    uint32_t prod = u32(o + 5), soc = u32(o + 13); int patch = o[9] | o[10] << 8, rom = o[11] | o[12] << 8, rv = (rom & 0xf00) >> 4 | (rom & 15);
    logi("chip: product %08x soc %08x rom %04x patch %04x", prod, soc, rom, patch);
    uint8_t br = 0x11; rts(0); kask(0xfc48, &br, 1, 0, NULL, 0); ioctl(tty, TCSBRK, 1); ms(10); kiirus(3200000); ms(100); ioctl(tty, TCFLSH, TCIFLUSH); rn = 0; rts(1); ms(50);
    char n[64]; int len; snprintf(n, sizeof n, "crbtfw%02x.tlv", rv); uint8_t *d = fail(k, n, &len); lae(d, len, d[0] == 1 ? d[14] : 0, n); ms(20);
    snprintf(n, sizeof n, "crnv%02x%s.bin", rv, soc == 0x40014320 ? "u" : ""); d = fail(k, n, &len);
    int i = (d[0] == 4) ? 4 : 0;
    while (i + 4 <= len) { int t = d[i], e = i + 4 + (u32(d + i) >> 8); i += 4;
        while (i + 12 <= e && e <= len) { int id = d[i] | d[i + 1] << 8, l = d[i + 2] | d[i + 3] << 8; uint8_t *x = d + i + 12;
            if (t == 2 && id == 17 && l >= 3) { x[0] &= ~0x80; x[1] = br; }
            if (t == 2 && id == 27 && l >= 1) x[0] &= ~1;
            if (t == 2 && id == 2 && l == 6 && af) { FILE *f = fopen(af, "rb"); uint8_t a[6]; if (f && fread(a, 1, 6, f) == 6) { memcpy(x, a, 6); logi("factory address set"); } if (f) fclose(f); }
            i += 12 + l; }
        i = e; }
    lae(d, len, 0, n); ms(10);
    r = kask(0x0c03, NULL, 0, 0x0e, o, 3000); if (!r || o[6]) surm("HCI reset"); logi("HCI reset OK");
    r = kask(0x1001, NULL, 0, 0x0e, o, 2000); if (r < 15) surm("no answer to HCI version"); logi("HCI version %d, manufacturer 0x%04x", o[7], o[11] | o[12] << 8);
    if (proov) { logi("TRIAL OK"); maha(); return 0; }
    /* open only now: the kernel creates the device by itself 1 s after opening */
    if ((vhci = open("/dev/vhci", O_RDWR | O_CLOEXEC)) < 0) surm("opening /dev/vhci");
    uint8_t a[2] = {0xff, 0}, b[4096]; if (write(vhci, a, 2) != 2) surm("creating vhci");
    r = read(vhci, b, sizeof b); if (r < 4 || b[0] != 0xff) surm("vhci answer"); alarm(0); logi("bridge running: hci%d", b[2] | b[3] << 8);
    int li = lyliti(), rf = open("/dev/rfkill", O_RDWR | O_NONBLOCK | O_CLOEXEC), rv2 = 0;
    if (li >= 0 && rf >= 0) { struct rfkill_event e; memset(&e, 0, sizeof e); e.idx = li; e.op = RFKILL_OP_CHANGE; e.type = RFKILL_TYPE_BLUETOOTH;
        while (read(rf, b, RFKILL_EVENT_SIZE_V1) > 0) {}
        if (write(rf, &e, RFKILL_EVENT_SIZE_V1) < 0) logi("switch: %s", strerror(errno)); }
    fcntl(vhci, F_SETFL, O_NONBLOCK); fcntl(tty, F_SETFL, O_NONBLOCK);
    while (!lopp) {
        struct pollfd f[3] = {{tty, POLLIN, 0}, {vhci, POLLIN, 0}, {rf, POLLIN, 0}}; if (poll(f, 3, -1) < 0) continue;
        if (f[2].revents) { struct rfkill_event e; while (read(rf, &e, RFKILL_EVENT_SIZE_V1) == (ssize_t)RFKILL_EVENT_SIZE_V1) if ((int)e.idx == li && e.soft) { rv2 = 3; lopp = 1; } if (lopp) { logi("Bluetooth was switched off"); break; } }
        if ((f[0].revents | f[1].revents) & (POLLERR | POLLHUP | POLLNVAL)) surm("connection lost");
        if (f[1].revents) while ((r = read(vhci, b, sizeof b)) > 0) if (b[0] >= 1 && b[0] <= 3) kirjuta(tty, b, r);
        if (f[0].revents) while ((r = pakett(b, sizeof b, 0)) > 0) if (write(vhci, b, r) != r && errno != ENXIO) logi("vhci write: %s", strerror(errno));
    }
    logi("stopping"); maha(); return rv2;
}
