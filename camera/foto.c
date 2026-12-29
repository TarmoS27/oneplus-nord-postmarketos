/* avicii-foto: teeb ühe foto otse vendori camera3 HAL-iga (Androidi chrootis, bionic).
   Puhvrid AHardwareBuffer kaudu (gralloc allocator-teenus). Ei kirjuta midagi peale /data/avicii-foto/. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <pthread.h>
#include <poll.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>

#define L(...) dprintf(2, __VA_ARGS__)

/* ---- libhardware / camera3 ABI (LP64) ---- */
typedef struct hw_module_t hw_module_t;
typedef struct hw_device_t hw_device_t;
typedef struct { int (*open)(const hw_module_t*, const char*, hw_device_t**); } hw_module_methods_t;
struct hw_module_t { uint32_t tag; uint16_t module_api_version, hal_api_version; const char *id, *name, *author;
  hw_module_methods_t *methods; void *dso; uint64_t reserved[32-7]; };
struct hw_device_t { uint32_t tag, version; hw_module_t *module; uint64_t reserved[12]; int (*close)(hw_device_t*); };
typedef struct camera_metadata camera_metadata_t;
struct camera_info { int facing, orientation; uint32_t device_version; const camera_metadata_t *static_camera_characteristics;
  int resource_cost; char **conflicting_devices; size_t conflicting_devices_length; };
typedef struct camera_module_callbacks { void (*dev_status)(const struct camera_module_callbacks*, int, int);
  void (*torch_status)(const struct camera_module_callbacks*, const char*, int); } camera_module_callbacks_t;
typedef struct { void *p[16]; } vendor_tag_ops_t; /* vendor_tag_ops: 5 fn ptr + reserved[8] */
typedef struct { hw_module_t common; int (*get_number_of_cameras)(void); int (*get_camera_info)(int, struct camera_info*);
  int (*set_callbacks)(const camera_module_callbacks_t*); void (*get_vendor_tag_ops)(vendor_tag_ops_t*);
  void *open_legacy, *set_torch_mode; int (*init)(void); void *rest[5]; } camera_module_t;
typedef const struct native_handle *buffer_handle_t;
typedef struct camera3_stream { int stream_type; uint32_t width, height; int format; uint32_t usage, max_buffers; void *priv;
  int32_t data_space; int rotation; const char *physical_camera_id; void *reserved[6]; } camera3_stream_t;
typedef struct { uint32_t num_streams; camera3_stream_t **streams; uint32_t operation_mode; const camera_metadata_t *session_parameters; } camera3_stream_configuration_t;
typedef struct { camera3_stream_t *stream; buffer_handle_t *buffer; int status, acquire_fence, release_fence; } camera3_stream_buffer_t;
typedef struct { uint32_t frame_number; const camera_metadata_t *settings; camera3_stream_buffer_t *input_buffer;
  uint32_t num_output_buffers; const camera3_stream_buffer_t *output_buffers; uint32_t num_physcam_settings;
  const char **physcam_id; const camera_metadata_t **physcam_settings; } camera3_capture_request_t;
typedef struct { uint32_t frame_number; const camera_metadata_t *result; uint32_t num_output_buffers;
  const camera3_stream_buffer_t *output_buffers; const camera3_stream_buffer_t *input_buffer; uint32_t partial_result;
  uint32_t n_phys; const char **phys_ids; const camera_metadata_t **phys_meta; } camera3_capture_result_t;
typedef struct { int type; union { struct { uint32_t frame_number; camera3_stream_t *stream; int error_code; } error;
  struct { uint32_t frame_number; uint64_t timestamp; } shutter; } m; } camera3_notify_msg_t;
typedef struct camera3_callback_ops { void (*process_capture_result)(const struct camera3_callback_ops*, const camera3_capture_result_t*);
  void (*notify)(const struct camera3_callback_ops*, const camera3_notify_msg_t*);
  int (*request_stream_buffers)(const struct camera3_callback_ops*, uint32_t, const void*, uint32_t*, void*);
  void (*return_stream_buffers)(const struct camera3_callback_ops*, uint32_t, const camera3_stream_buffer_t* const*); } camera3_callback_ops_t;
typedef struct camera3_device camera3_device_t;
typedef struct { int (*initialize)(const camera3_device_t*, const camera3_callback_ops_t*);
  int (*configure_streams)(const camera3_device_t*, camera3_stream_configuration_t*); void *register_stream_buffers;
  const camera_metadata_t *(*construct_default_request_settings)(const camera3_device_t*, int);
  int (*process_capture_request)(const camera3_device_t*, camera3_capture_request_t*); void *get_vendor_tag_ops;
  void (*dump)(const camera3_device_t*, int); int (*flush)(const camera3_device_t*); void *reserved[8]; } camera3_device_ops_t;
struct camera3_device { hw_device_t common; camera3_device_ops_t *ops; void *priv; };

extern int hw_get_module(const char*, const hw_module_t**);
typedef struct { size_t index; uint32_t tag; uint8_t type; size_t count; union { uint8_t *u8; int32_t *i32; float *f; int64_t *i64; double *d; void *r; } data; } camera_metadata_ro_entry_t;
extern int find_camera_metadata_ro_entry(const camera_metadata_t*, uint32_t, camera_metadata_ro_entry_t*);
extern int set_camera_metadata_vendor_ops(const vendor_tag_ops_t*);
extern camera_metadata_t *clone_camera_metadata(const camera_metadata_t*);
extern void dump_camera_metadata(const camera_metadata_t*, int, int);

/* ---- AHardwareBuffer ---- */
typedef struct AHardwareBuffer AHardwareBuffer;
typedef struct { uint32_t width, height, layers, format; uint64_t usage; uint32_t stride, rfu0; uint64_t rfu1; } AHardwareBuffer_Desc;
typedef struct { void *data; uint32_t pixelStride, rowStride; } AHardwareBuffer_Plane;
typedef struct { uint32_t planeCount; AHardwareBuffer_Plane planes[4]; } AHardwareBuffer_Planes;
typedef struct { int32_t left, top, right, bottom; } ARect;
extern int AHardwareBuffer_allocate(const AHardwareBuffer_Desc*, AHardwareBuffer**);
extern const struct native_handle *AHardwareBuffer_getNativeHandle(const AHardwareBuffer*);
extern int AHardwareBuffer_lock(AHardwareBuffer*, uint64_t, int32_t, const ARect*, void**);
extern int AHardwareBuffer_lockPlanes(AHardwareBuffer*, uint64_t, int32_t, const ARect*, AHardwareBuffer_Planes*);
extern int AHardwareBuffer_unlock(AHardwareBuffer*, int32_t*);

#define FMT_BLOB 0x21
#define FMT_YUV 0x23
#define TAG_SCALER_STREAM_CONFIGS 0xD000A
#define TAG_JPEG_MAX_SIZE 0x70009
#define TAG_SENSOR_ORIENTATION 0xE000E
#define CPU_READ 3ULL

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int done_bufs[64]; /* frame_number -> tagasi tulnud puhvreid */
static int errors;

static void on_result(const camera3_callback_ops_t *o, const camera3_capture_result_t *r) {
  (void)o;
  pthread_mutex_lock(&mu);
  for (uint32_t i = 0; i < r->num_output_buffers; i++) {
    const camera3_stream_buffer_t *b = &r->output_buffers[i];
    if (b->release_fence >= 0) { struct pollfd p = { b->release_fence, POLLIN, 0 }; poll(&p, 1, 3000); close(b->release_fence); }
    if (b->status) { L("  kaader %u: puhvri viga (status %d)\n", r->frame_number, b->status); errors++; }
    done_bufs[r->frame_number & 63]++;
  }
  pthread_cond_broadcast(&cv);
  pthread_mutex_unlock(&mu);
}
static void on_notify(const camera3_callback_ops_t *o, const camera3_notify_msg_t *m) {
  (void)o;
  if (m->type == 1) { L("  HAL teatas vea: kaader %u kood %d\n", m->m.error.frame_number, m->m.error.error_code); pthread_mutex_lock(&mu); errors++; pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu); }
}
static int req_bufs(const camera3_callback_ops_t *o, uint32_t n, const void *a, uint32_t *nr, void *r) { (void)o;(void)n;(void)a;(void)r; *nr = 0; return 1; }
static void ret_bufs(const camera3_callback_ops_t *o, uint32_t n, const camera3_stream_buffer_t *const *b) { (void)o;(void)n;(void)b; }
static camera3_callback_ops_t cbops = { on_result, on_notify, req_bufs, ret_bufs };
static void st_cb(const camera_module_callbacks_t *c, int id, int s) { (void)c; L("  kaamera %d olek %d\n", id, s); }
static void to_cb(const camera_module_callbacks_t *c, const char *id, int s) { (void)c;(void)id;(void)s; }
static camera_module_callbacks_t modcb = { st_cb, to_cb };

static int wait_frame(uint32_t fn, int need, int ms) {
  int ok = 0;
  pthread_mutex_lock(&mu);
  for (int t = 0; t < ms / 50; t++) {
    if (done_bufs[fn & 63] >= need) { ok = 1; break; }
    pthread_mutex_unlock(&mu); usleep(50000); pthread_mutex_lock(&mu);
  }
  pthread_mutex_unlock(&mu);
  return ok;
}

extern int compress2(uint8_t*, unsigned long*, const uint8_t*, unsigned long, int);
extern unsigned long compressBound(unsigned long);
extern unsigned long crc32(unsigned long, const uint8_t*, unsigned int);
static void be32(uint8_t *p, uint32_t v) { p[0]=v>>24; p[1]=v>>16; p[2]=v>>8; p[3]=v; }
static void png_chunk(FILE *f, const char *t, const uint8_t *d, uint32_t n) {
  uint8_t h[8]; be32(h, n); memcpy(h+4, t, 4); fwrite(h, 1, 8, f); if (n) fwrite(d, 1, n, f);
  unsigned long c = crc32(0, (const uint8_t*)t, 4); if (n) c = crc32(c, d, n); uint8_t cc[4]; be32(cc, c); fwrite(cc, 1, 4, f); }
static void save_png(AHardwareBuffer *ab, uint32_t w, uint32_t h, int rot, const char *path) {
  /* rot: 0, 90 (päripäeva) või 270 — pildi püstiseks pööramine sensori suuna järgi */
  AHardwareBuffer_Planes pl; memset(&pl, 0, sizeof pl);
  if (AHardwareBuffer_lockPlanes(ab, CPU_READ, -1, NULL, &pl) || pl.planeCount < 3) { L("YUV lukustus ebaõnnestus (png)\n"); return; }
  uint32_t ow = rot ? h : w, oh = rot ? w : h;
  size_t rl = (size_t)ow * 3 + 1, raw_n = rl * oh; uint8_t *raw = malloc(raw_n);
  if (!raw) { AHardwareBuffer_unlock(ab, NULL); L("mälu otsas\n"); return; }
  const uint8_t *P0 = pl.planes[0].data, *PU = pl.planes[2].data, *PV = pl.planes[1].data;
  uint32_t s0 = pl.planes[0].rowStride, sU = pl.planes[2].rowStride, sV = pl.planes[1].rowStride;
  uint32_t p0 = pl.planes[0].pixelStride, pU = pl.planes[2].pixelStride, pV = pl.planes[1].pixelStride;
  for (uint32_t oy = 0; oy < oh; oy++) {
    uint8_t *row = raw + rl * oy; row[0] = 0; row++;
    for (uint32_t ox = 0; ox < ow; ox++) {
      uint32_t x, y;
      if (rot == 90) { x = oy; y = h - 1 - ox; } else if (rot == 270) { x = w - 1 - oy; y = ox; } else { x = ox; y = oy; }
      int yy = P0[y * s0 + x * p0] - 16, u = PU[(y/2) * sU + (x/2) * pU] - 128, v = PV[(y/2) * sV + (x/2) * pV] - 128;
      int r = (298*yy + 409*v + 128) >> 8, g = (298*yy - 100*u - 208*v + 128) >> 8, b = (298*yy + 516*u + 128) >> 8;
      row[ox*3] = r < 0 ? 0 : r > 255 ? 255 : r; row[ox*3+1] = g < 0 ? 0 : g > 255 ? 255 : g; row[ox*3+2] = b < 0 ? 0 : b > 255 ? 255 : b;
    }
  }
  AHardwareBuffer_unlock(ab, NULL);
  unsigned long zn = compressBound(raw_n); uint8_t *z = malloc(zn);
  if (!z || compress2(z, &zn, raw, raw_n, 3)) { L("pakkimine ebaõnnestus\n"); free(raw); free(z); return; }
  free(raw);
  FILE *f = fopen(path, "wb"); if (!f) { L("ei saa kirjutada %s\n", path); free(z); return; }
  fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
  uint8_t ih[13]; be32(ih, ow); be32(ih+4, oh); ih[8]=8; ih[9]=2; ih[10]=ih[11]=ih[12]=0;
  png_chunk(f, "IHDR", ih, 13); png_chunk(f, "IDAT", z, zn); png_chunk(f, "IEND", NULL, 0); fclose(f); free(z);
  L("salvestatud %s (%ux%u, %lu baiti)\n", path, ow, oh, zn);
}
static void save_ppm(AHardwareBuffer *ab, uint32_t w, uint32_t h, const char *path) {
  AHardwareBuffer_Planes pl; memset(&pl, 0, sizeof pl);
  if (AHardwareBuffer_lockPlanes(ab, CPU_READ, -1, NULL, &pl) || pl.planeCount < 3) { L("YUV lukustus ebaõnnestus\n"); return; }
  FILE *f = fopen(path, "wb"); if (!f) { AHardwareBuffer_unlock(ab, NULL); return; }
  fprintf(f, "P6\n%u %u\n255\n", w, h);
  unsigned char *row = malloc(w * 3);
  for (uint32_t y = 0; y < h; y++) {
    const uint8_t *Y = (const uint8_t*)pl.planes[0].data + y * pl.planes[0].rowStride;
    const uint8_t *U = (const uint8_t*)pl.planes[2].data + (y/2) * pl.planes[2].rowStride;
    const uint8_t *V = (const uint8_t*)pl.planes[1].data + (y/2) * pl.planes[1].rowStride;
    for (uint32_t x = 0; x < w; x++) {
      int yy = Y[x * pl.planes[0].pixelStride] - 16, u = U[(x/2) * pl.planes[2].pixelStride] - 128, v = V[(x/2) * pl.planes[1].pixelStride] - 128;
      int r = (298*yy + 409*v + 128) >> 8, g = (298*yy - 100*u - 208*v + 128) >> 8, b = (298*yy + 516*u + 128) >> 8;
      row[x*3] = r < 0 ? 0 : r > 255 ? 255 : r; row[x*3+1] = g < 0 ? 0 : g > 255 ? 255 : g; row[x*3+2] = b < 0 ? 0 : b > 255 ? 255 : b;
    }
    fwrite(row, 1, w * 3, f);
  }
  free(row); fclose(f); AHardwareBuffer_unlock(ab, NULL);
  L("salvestatud %s (%ux%u)\n", path, w, h);
}

static int save_jpeg(AHardwareBuffer *ab, uint32_t size, const char *path) {
  void *p = NULL;
  if (AHardwareBuffer_lock(ab, CPU_READ, -1, NULL, &p) || !p) { L("JPEG lukustus ebaõnnestus\n"); return -1; }
  const uint8_t *d = p; uint32_t len = 0;
  struct { uint16_t id; uint32_t size; } blob; memcpy(&blob, d + size - sizeof blob, sizeof blob);
  if (blob.id == 0x00FF && blob.size > 0 && blob.size < size) len = blob.size;
  else if (d[0] == 0xFF && d[1] == 0xD8) { for (uint32_t i = size - 2; i > 2; i--) if (d[i] == 0xFF && d[i+1] == 0xD9) { len = i + 2; break; } }
  L("JPEG: algus %02x %02x, blob id %#x, pikkus %u\n", d[0], d[1], blob.id, len);
  if (len) { FILE *f = fopen(path, "wb"); if (f) { fwrite(d, 1, len, f); fclose(f); L("salvestatud %s (%u baiti)\n", path, len); } }
  AHardwareBuffer_unlock(ab, NULL);
  return len ? 0 : -1;
}

int main(int argc, char **argv) {
  const char *cam = argc > 1 ? argv[1] : "0";
  int nprev = argc > 2 ? atoi(argv[2]) : 30;
  int jpeg = argc > 3 && !strcmp(argv[3], "jpeg");
  int nopreview_save = argc > 4;
  const camera_module_t *m = NULL;
  L("== avicii-foto: kaamera %s\n", cam);
  if (hw_get_module("camera", (const hw_module_t**)&m) || !m) { L("hw_get_module ebaõnnestus\n"); return 2; }
  L("moodul: %s (api %#x)\n", m->common.name, m->common.module_api_version);
  if (m->get_vendor_tag_ops) { static vendor_tag_ops_t vt; m->get_vendor_tag_ops(&vt); L("vendor tags: %d\n", set_camera_metadata_vendor_ops(&vt)); }
  if (m->init && (m->common.module_api_version & 0xff) >= 4) L("init: %d\n", m->init());
  m->set_callbacks(&modcb);
  L("kaameraid: %d\n", m->get_number_of_cameras());
  struct camera_info ci; memset(&ci, 0, sizeof ci);
  int id = atoi(cam);
  if (m->get_camera_info(id, &ci)) { L("get_camera_info ebaõnnestus\n"); return 3; }
  L("suund %d, pööre %d, seadme versioon %#x\n", ci.facing, ci.orientation, ci.device_version);
  camera_metadata_ro_entry_t e;
  uint32_t bw = 0, bh = 0, yw = 0, yh = 0, jmax = 0;
  if (!find_camera_metadata_ro_entry(ci.static_camera_characteristics, TAG_SCALER_STREAM_CONFIGS, &e))
    for (size_t i = 0; i + 3 < e.count; i += 4) { int32_t *q = e.data.i32 + i; if (q[3]) continue;
      if (q[0] == FMT_BLOB && (uint32_t)(q[1]*q[2]) > bw*bh) { bw = q[1]; bh = q[2]; } }
  if (!find_camera_metadata_ro_entry(ci.static_camera_characteristics, TAG_SCALER_STREAM_CONFIGS, &e))
    for (size_t i = 0; i + 3 < e.count; i += 4) { int32_t *q = e.data.i32 + i; if (q[3] || q[0] != FMT_YUV) continue;
      if ((uint64_t)q[1]*bh == (uint64_t)q[2]*bw && q[1] <= 1600 && (uint32_t)q[1] > yw) { yw = q[1]; yh = q[2]; } }
  if (!yw && !find_camera_metadata_ro_entry(ci.static_camera_characteristics, TAG_SCALER_STREAM_CONFIGS, &e))
    for (size_t i = 0; i + 3 < e.count; i += 4) { int32_t *q = e.data.i32 + i; if (q[3] || q[0] != FMT_YUV) continue;
      if (q[1] <= 1600 && (uint32_t)q[1] > yw) { yw = q[1]; yh = q[2]; } }
  uint32_t fw = 0, fh = 0;
  if (!find_camera_metadata_ro_entry(ci.static_camera_characteristics, TAG_SCALER_STREAM_CONFIGS, &e))
    for (size_t i = 0; i + 3 < e.count; i += 4) { int32_t *q = e.data.i32 + i; if (q[3] || q[0] != FMT_YUV) continue;
      if ((uint64_t)q[1]*bh == (uint64_t)q[2]*bw && (uint32_t)q[1] > fw) { fw = q[1]; fh = q[2]; } }
  L("suurim YUV %ux%u\n", fw, fh);
  { int fd = open("/data/avicii-foto/omadused.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644); if (fd >= 0) { dump_camera_metadata(ci.static_camera_characteristics, fd, 2); close(fd); } }
  if (!find_camera_metadata_ro_entry(ci.static_camera_characteristics, TAG_JPEG_MAX_SIZE, &e) && e.count) jmax = e.data.i32[0];
  if (!jmax && bw) { jmax = bw * bh * 3 / 2; L("JPEG_MAX_SIZE puudub, kasutan %u\n", jmax); }
  L("JPEG suurim %ux%u (puhver %u B), eelvaade YUV %ux%u\n", bw, bh, jmax, yw, yh);
  if (!bw || !yw || !jmax || !fw) { L("sobivaid voogusid ei leitud\n"); return 4; }

  hw_device_t *hd = NULL;
  int r = m->common.methods->open(&m->common, cam, &hd);
  L("open: %d\n", r); if (r || !hd) return 5;
  camera3_device_t *dev = (camera3_device_t*)hd;
  r = dev->ops->initialize(dev, &cbops); L("initialize: %d\n", r); if (r) return 6;

  camera3_stream_t sy = { 0, yw, yh, FMT_YUV, 0, 0, NULL, 0, 0, NULL, {0} };
  camera3_stream_t sj = { 0, bw, bh, FMT_BLOB, 0, 0, NULL, 0x08C20000, 0, NULL, {0} };
  if (!jpeg) { sj.width = fw; sj.height = fh; sj.format = FMT_YUV; sj.data_space = 0; }
  camera3_stream_t *sl[2] = { &sy, &sj };
  camera3_stream_configuration_t sc = { 2, sl, 0, NULL };
  r = dev->ops->configure_streams(dev, &sc);
  L("configure_streams: %d (yuv usage %#x max %u; jpeg usage %#x max %u)\n", r, sy.usage, sy.max_buffers, sj.usage, sj.max_buffers);
  if (r) return 7;

  AHardwareBuffer *ay = NULL, *aj = NULL;
  AHardwareBuffer_Desc dy = { yw, yh, 1, FMT_YUV, (uint64_t)sy.usage | CPU_READ, 0, 0, 0 };
  AHardwareBuffer_Desc dj = { jmax, 1, 1, FMT_BLOB, (uint64_t)sj.usage | CPU_READ, 0, 0, 0 };
  if (!jpeg) { dj.width = fw; dj.height = fh; dj.format = FMT_YUV; }
  int ra = AHardwareBuffer_allocate(&dy, &ay), rb = AHardwareBuffer_allocate(&dj, &aj);
  L("puhvrid: yuv %d, jpeg %d\n", ra, rb); if (ra || rb) return 8;
  buffer_handle_t hy = AHardwareBuffer_getNativeHandle(ay), hj = AHardwareBuffer_getNativeHandle(aj);

  camera_metadata_t *prev = clone_camera_metadata(dev->ops->construct_default_request_settings(dev, 1));
  camera_metadata_t *still = clone_camera_metadata(dev->ops->construct_default_request_settings(dev, 2));
  L("vaikeseaded: eelvaade %p, foto %p\n", (void*)prev, (void*)still);
  if (!prev || !still) return 9;

  uint32_t fn = 0;
  for (int i = 0; i < nprev; i++, fn++) {
    camera3_stream_buffer_t ob = { &sy, &hy, 0, -1, -1 };
    camera3_capture_request_t rq = { fn, (i == 0) ? prev : NULL, NULL, 1, &ob, 0, NULL, NULL };
    r = dev->ops->process_capture_request(dev, &rq);
    if (r) { L("eelvaate päring %u: %d\n", fn, r); return 10; }
    if (!wait_frame(fn, 1, 5000)) { L("eelvaate kaader %u ei tulnud tagasi\n", fn); return 11; }
  }
  L("eelvaade: %d kaadrit, vigu %d\n", nprev, errors);
  camera3_stream_buffer_t ob2[2] = { { &sy, &hy, 0, -1, -1 }, { &sj, &hj, 0, -1, -1 } };
  camera3_capture_request_t rq2 = { fn, still, NULL, 2, ob2, 0, NULL, NULL };
  r = dev->ops->process_capture_request(dev, &rq2);
  L("foto päring: %d\n", r);
  int got = r ? 0 : wait_frame(fn, 2, 10000);
  L("foto %s, vigu %d\n", got ? "valmis" : "EI TULNUD", errors);
  if (!nopreview_save) save_ppm(ay, yw, yh, "/data/avicii-foto/eelvaade.ppm");
  if (got && jpeg) save_jpeg(aj, jmax, "/data/avicii-foto/foto.jpg");
  if (got && !jpeg) save_png(aj, fw, fh, (ci.orientation == 90 || ci.orientation == 270) ? ci.orientation : 0, argc > 4 ? argv[4] : "/data/avicii-foto/foto.png");
  if (dev->ops->flush) dev->ops->flush(dev);
  hd->close(hd);
  L("== valmis\n");
  _exit(got ? 0 : 12);
}

/* bionic käivitus ilma NDK crtbegin-ita */
typedef struct { void (**preinit_array)(void); void (**init_array)(void); void (**fini_array)(void); } structors_array_t;
extern void __libc_init(void*, void (*)(void), int (*)(int, char**, char**), structors_array_t*) __attribute__((noreturn));
static int main3(int c, char **v, char **e) { (void)e; return main(c, v); }
void start_c(void *raw) { static structors_array_t s; __libc_init(raw, NULL, main3, &s); }
__asm__(".globl _start\n.type _start,%function\n_start:\n mov x0, sp\n b start_c\n");
