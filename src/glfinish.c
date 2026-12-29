// phoc (wlroots gles2) ends a frame with glFlush and expects the display to wait for the GPU (implicit sync).
// KGSL/zink does not do that -> the display may read an unfinished frame (wallpaper shines through). glFlush -> glFinish.
#define _GNU_SOURCE
#include <dlfcn.h>
void glFlush(void) {
	static void (*fin)(void);
	if (!fin) fin = (void (*)(void))dlsym(RTLD_NEXT, "glFinish");
	fin();
}
