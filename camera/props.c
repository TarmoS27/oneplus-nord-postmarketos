/* avicii: replacement for Android's property system without init. All processes read and write one file
 * (lines "key=value", the last one counts). Loaded with LD_PRELOAD in place of bionic's __system_property_*. */
typedef unsigned long size_t; typedef long ssize_t; typedef long off_t;
struct timespec { long tv_sec; long tv_nsec; };
extern int open(const char*, int, ...); extern ssize_t read(int, void*, size_t); extern ssize_t write(int, const void*, size_t);
extern int close(int); extern off_t lseek(int, off_t, int); extern int nanosleep(const struct timespec*, struct timespec*);
extern int clock_gettime(int, struct timespec*);
#define FILE_PATH "/data/avicii-props.txt"
#define MAXE 4096
#define VMAX 256
typedef struct prop_info { char name[96]; char val[VMAX]; unsigned serial; } prop_info;
static prop_info E[MAXE]; static int NE; static long loaded = -1; static volatile int lk;
static char buf[1 << 20];
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static int seq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void scpy(char *d, const char *s, int max) { int i = 0; for (; s[i] && i < max - 1; i++) d[i] = s[i]; d[i] = 0; }
static void lock(void) { while (__atomic_exchange_n(&lk, 1, __ATOMIC_ACQUIRE)) ; }
static void unlock(void) { __atomic_store_n(&lk, 0, __ATOMIC_RELEASE); }
static prop_info *lookup(const char *n, int create) {
  for (int i = 0; i < NE; i++) if (seq(E[i].name, n)) return &E[i];
  if (!create || NE >= MAXE) return 0;
  prop_info *p = &E[NE++]; scpy(p->name, n, sizeof p->name); p->val[0] = 0; p->serial = 0; return p;
}
static void reload(void) {
  int fd = open(FILE_PATH, 0 /*O_RDONLY*/); if (fd < 0) return;
  long sz = lseek(fd, 0, 2); if (sz == loaded) { close(fd); return; }
  lseek(fd, 0, 0); long n = 0, r;
  while (n < (long)sizeof buf - 1 && (r = read(fd, buf + n, sizeof buf - 1 - n)) > 0) n += r;
  close(fd); buf[n] = 0;
  for (int i = 0; i < NE; i++) E[i].serial = 0;   /* serial = how often the key occurs in the file (*2, even = stable) */
  char *s = buf;
  while (*s) {
    char *e = s; while (*e && *e != '\n') e++;
    char save = *e; *e = 0;
    if (*s && *s != '#') { char *q = s; while (*q && *q != '=') q++;
      if (*q == '=') { *q = 0; prop_info *p = lookup(s, 1); if (p) { scpy(p->val, q + 1, VMAX); p->serial += 2; } *q = '='; } }
    *e = save; s = *e ? e + 1 : e;
  }
  loaded = sz;
}
const prop_info *__system_property_find(const char *name) { lock(); reload(); prop_info *p = lookup(name, 0); unlock(); return p; }
int __system_property_read(const prop_info *pi, char *name, char *value) {
  if (name) scpy(name, pi->name, 32); if (value) scpy(value, pi->val, 92); return slen(pi->val) > 91 ? 91 : slen(pi->val);
}
void __system_property_read_callback(const prop_info *pi, void (*cb)(void *, const char *, const char *, unsigned), void *c) {
  char v[VMAX]; lock(); scpy(v, pi->val, VMAX); unsigned s = pi->serial; unlock(); cb(c, pi->name, v, s);
}
int __system_property_get(const char *name, char *value) {
  const prop_info *p = __system_property_find(name); if (!p) { value[0] = 0; return 0; }
  scpy(value, p->val, 92); return slen(value);
}
int __system_property_set(const char *key, const char *value) {
  char line[400]; int k = slen(key), v = slen(value); if (k + v + 2 > (int)sizeof line) return -1;
  for (int i = 0; i < k; i++) line[i] = key[i]; line[k] = '='; for (int i = 0; i < v; i++) line[k + 1 + i] = value[i]; line[k + 1 + v] = '\n';
  int fd = open(FILE_PATH, 02 | 02000 | 0100, 0666); /* O_RDWR|O_APPEND|O_CREAT */ if (fd < 0) return -1;
  write(fd, line, k + v + 2); close(fd); return 0;
}
unsigned __system_property_serial(const prop_info *pi) { lock(); reload(); unsigned s = pi->serial; unlock(); return s; }
unsigned __system_property_area_serial(void) { lock(); reload(); unsigned s = (unsigned)loaded; unlock(); return s; }
int __system_property_foreach(void (*fn)(const prop_info *, void *), void *c) { lock(); reload(); int n = NE; unlock(); for (int i = 0; i < n; i++) fn(&E[i], c); return 0; }
int __system_properties_init(void) { return 0; }
static long now_ms(void) { struct timespec t; clock_gettime(1, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
_Bool __system_property_wait(const prop_info *pi, unsigned old, unsigned *newp, const struct timespec *to) {
  long end = to ? now_ms() + to->tv_sec * 1000 + to->tv_nsec / 1000000 : -1;
  struct timespec d = { 0, 50 * 1000000 };
  for (;;) {
    unsigned s = pi ? __system_property_serial(pi) : __system_property_area_serial();
    if (s != old) { if (newp) *newp = s; return 1; }
    if (end >= 0 && now_ms() >= end) return 0;
    nanosleep(&d, 0);
  }
}
unsigned __system_property_wait_any(unsigned old) { unsigned n = old; __system_property_wait(0, old, &n, 0); return n; }
/* SELinux: the kernel has no Android policy ("Unknown class service_manager") -> allow everything (the kernel is permissive anyway). */
int selinux_check_access(const char *s, const char *t, const char *c, const char *p, void *a) { return 0; }
