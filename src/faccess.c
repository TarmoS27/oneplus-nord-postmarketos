/* Kernel 4.19 has no faccessat2 system call: with AT_SYMLINK_NOFOLLOW musl returns
 * EINVAL and GLib thinks the file does not exist. This does the same check with fstatat. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
int faccessat(int fd, const char *path, int mode, int flags)
{
    if (!flags) return syscall(SYS_faccessat, fd, path, mode);
    int r = syscall(SYS_faccessat2, fd, path, mode, flags);
    if (r == 0 || errno != ENOSYS) return r;
    if (flags & ~(AT_EACCESS | AT_SYMLINK_NOFOLLOW)) { errno = EINVAL; return -1; }
    if (flags & AT_SYMLINK_NOFOLLOW) {
        struct stat st;
        if (fstatat(fd, path, &st, AT_SYMLINK_NOFOLLOW)) return -1;
        if (mode == F_OK || S_ISLNK(st.st_mode)) return 0;
    }
    if ((flags & AT_EACCESS) && (geteuid() != getuid() || getegid() != getgid())) { errno = EINVAL; return -1; }
    return syscall(SYS_faccessat, fd, path, mode);
}
