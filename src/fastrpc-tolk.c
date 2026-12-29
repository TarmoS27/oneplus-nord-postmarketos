// avicii: translator from hexagonrpcd (new kernel's /dev/fastrpc-* interface) to the downstream 4.19 /dev/adsprpc-smd.
// Use: LD_PRELOAD for hexagonrpcd only. Writes nothing to hardware by itself; it only converts ioctls.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>

struct ml_invoke { uint32_t handle, sc; uint64_t args; };
struct ml_arg { uint64_t ptr, length; int32_t fd; uint32_t attr; };
struct ml_mmap { int32_t fd; uint32_t flags; uint64_t vaddrin, size, vaddrout; };
struct ml_munmap { uint64_t vaddrout, size; };
#define ML_INVOKE _IOWR('R', 3, struct ml_invoke)
#define ML_INIT_ATTACH _IO('R', 4)
#define ML_MMAP _IOWR('R', 6, struct ml_mmap)
#define ML_MUNMAP _IOWR('R', 7, struct ml_munmap)
#define ML_INIT_ATTACH_SNS _IO('R', 8)

struct ds_buf { void *pv; size_t len; };
struct ds_invoke { uint32_t handle, sc; void *pra; };
struct ds_invoke_fd { struct ds_invoke inv; int *fds; };
struct ds_init { uint32_t flags; uintptr_t file; uint32_t filelen; int32_t filefd; uintptr_t mem; uint32_t memlen; int32_t memfd; };
struct ds_mmap64 { int fd; uint32_t flags; uint64_t vaddrin; size_t size; uint64_t vaddrout; };
struct ds_munmap64 { uint64_t vaddrout; size_t size; };
#define DS_INVOKE_FD _IOWR('R', 4, struct ds_invoke_fd)
#define DS_INIT _IOWR('R', 6, struct ds_init)
#define DS_GETINFO _IOWR('R', 8, uint32_t)
#define DS_MMAP64 _IOWR('R', 14, struct ds_mmap64)
#define DS_MUNMAP64 _IOWR('R', 15, struct ds_munmap64)

static int rpc_fd = -1;
static int (*r_open)(const char *, int, ...);
static int (*r_ioctl)(int, int, ...);

int open(const char *p, int fl, ...) {
	if (!r_open) r_open = dlsym(RTLD_NEXT, "open");
	mode_t m = 0;
	if (fl & O_CREAT) { va_list a; va_start(a, fl); m = va_arg(a, int); va_end(a); }
	if (p && strncmp(p, "/dev/fastrpc-adsp", 17) == 0) {
		if (!r_ioctl) r_ioctl = dlsym(RTLD_NEXT, "ioctl");
		int fd = r_open("/dev/adsprpc-smd-secure", O_RDWR);   /* ATTACH needs the secure node */
		if (fd < 0) return fd;
		uint32_t info = 0;                       /* ADSP domain */
		if (r_ioctl(fd, DS_GETINFO, &info) < 0) fprintf(stderr, "translator: GETINFO error %d\n", errno);
		rpc_fd = fd; fprintf(stderr, "translator: %s -> /dev/adsprpc-smd-secure (fd %d)\n", p, fd);
		return fd;
	}
	return r_open(p, fl, m);
}

int ioctl(int fd, int req, ...) {
	if (!r_ioctl) r_ioctl = dlsym(RTLD_NEXT, "ioctl");
	va_list a; va_start(a, req); void *arg = va_arg(a, void *); va_end(a);
	if (fd != rpc_fd) return r_ioctl(fd, req, arg);
	unsigned r = (unsigned)req;
	if (r == ML_INIT_ATTACH_SNS || r == ML_INIT_ATTACH) {
		struct ds_init i = { .flags = r == ML_INIT_ATTACH_SNS ? 3 : 0, .filefd = -1, .memfd = -1 };
		int ret = r_ioctl(fd, DS_INIT, &i);
		fprintf(stderr, "translator: INIT(%u) -> %d %s\n", i.flags, ret, ret ? strerror(errno) : "");
		return ret;
	}
	if (r == ML_INVOKE) {
		struct ml_invoke *m = arg; struct ml_arg *x = (struct ml_arg *)(uintptr_t)m->args;
		unsigned n = ((m->sc >> 16) & 0xff) + ((m->sc >> 8) & 0xff) + ((m->sc >> 4) & 0xf) + (m->sc & 0xf);
		struct ds_buf b[64]; int fds[64];
		if (n > 64) { errno = EINVAL; return -1; }
		for (unsigned i = 0; i < n; i++) { b[i].pv = (void *)(uintptr_t)x[i].ptr; b[i].len = x[i].length; fds[i] = x[i].fd; }
		struct ds_invoke_fd d = { { m->handle, m->sc, b }, fds };
		return r_ioctl(fd, DS_INVOKE_FD, &d);
	}
	if (r == ML_MMAP) {
		struct ml_mmap *m = arg; struct ds_mmap64 d = { m->fd, m->flags, m->vaddrin, m->size, 0 };
		int ret = r_ioctl(fd, DS_MMAP64, &d); m->vaddrout = d.vaddrout;
		fprintf(stderr, "translator: MMAP %llu -> %d\n", (unsigned long long)m->size, ret);
		return ret;
	}
	if (r == ML_MUNMAP) {
		struct ml_munmap *m = arg; struct ds_munmap64 d = { m->vaddrout, m->size };
		return r_ioctl(fd, DS_MUNMAP64, &d);
	}
	fprintf(stderr, "translator: unknown ioctl %#x\n", r); errno = ENOTTY; return -1;
}
