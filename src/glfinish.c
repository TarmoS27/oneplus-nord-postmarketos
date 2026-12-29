// phoc (wlroots gles2) lõpetab kaadri glFlush-iga ja eeldab, et kuvar ootab GPU järel (implicit sync).
// KGSL/zink seda ei tee -> kuvar võib lugeda poolikut kaadrit (taustapilt paistab läbi). glFlush -> glFinish.
#define _GNU_SOURCE
#include <dlfcn.h>
void glFlush(void) {
	static void (*fin)(void);
	if (!fin) fin = (void (*)(void))dlsym(RTLD_NEXT, "glFinish");
	fin();
}
