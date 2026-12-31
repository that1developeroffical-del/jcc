// jinx_runtime.c
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <pthread.h>

typedef struct {
    const char *data;
    int64_t len;
} slice_char;

typedef struct {
    void (*fn)(void*);
    void* ctx;
} jinx_thread_trampoline_args;

// Hardware Primitive Runtime Hooks (Hosted Layer)
typedef struct {
    void* base;
    int32_t width;
    int32_t height;
    int32_t cursor_x;
    int32_t cursor_y;
} jinx_monitor_t;

typedef struct {
    void* base;
    uint8_t modifiers;
    uint8_t last_key;
} jinx_kb_t;

typedef struct {
    void* base;
    uint32_t baud;
} jinx_sport_t;

typedef struct {
    void* base;
    uint64_t size_bytes;
} jinx_pstore_t;

typedef struct {
    void* base;
    uint64_t sector_count;
    uint32_t sector_size;
} jinx_sstore_t;

void jinx_pstore_init(jinx_pstore_t* p, uint64_t size_bytes) {
    if (!p) return;
    p->size_bytes = size_bytes > 0 ? size_bytes : 4096;
    if (!p->base) p->base = calloc(1, (size_t)p->size_bytes);
}

void jinx_pstore_free(jinx_pstore_t* p) {
    if (p && p->base) { free(p->base); p->base = NULL; }
}

void jinx_sstore_init(jinx_sstore_t* s, uint64_t sector_count, uint32_t sector_size) {
    if (!s) return;
    s->sector_count = sector_count > 0 ? sector_count : 128;
    s->sector_size = sector_size > 0 ? sector_size : 512;
    if (!s->base) s->base = calloc((size_t)s->sector_count, (size_t)s->sector_size);
}

void jinx_sstore_flush(jinx_sstore_t* s) {
    (void)s; // Flushes NVMe/SATA/virtio-blk write queue on bare metal
}

void jinx_sstore_free(jinx_sstore_t* s) {
    if (s && s->base) { free(s->base); s->base = NULL; }
}

static void* active_out_target = NULL;
static void* active_in_target = NULL;

void jinx_ostream_target(void* target) {
    active_out_target = target;
}

void jinx_istream_target(void* target) {
    active_in_target = target;
}

void jinx_monitor_clear(jinx_monitor_t* m) {
    if (m) { m->cursor_x = 0; m->cursor_y = 0; }
    printf("\033[2J\033[H");
    fflush(stdout);
}

void jinx_monitor_set_cursor(jinx_monitor_t* m, int32_t x, int32_t y) {
    if (m) { m->cursor_x = x; m->cursor_y = y; }
    printf("\033[%d;%dH", y + 1, x + 1);
    fflush(stdout);
}

void jinx_monitor_put_pixel(jinx_monitor_t* m, int32_t x, int32_t y, uint32_t rgba) {
    if (!m || !m->base || x < 0 || y < 0 || x >= m->width || y >= m->height) return;
    ((uint32_t*)m->base)[y * m->width + x] = rgba;
}

int32_t jinx_kb_poll(jinx_kb_t* k) {
    (void)k;
    return 1;
}

char jinx_kb_read_key(jinx_kb_t* k) {
    int c = getchar();
    if (k && c != EOF) k->last_key = (uint8_t)c;
    return (c == EOF) ? 0 : (char)c;
}

void jinx_sport_write_byte(jinx_sport_t* s, uint8_t b) {
    if (s && s->base) {
        *(volatile uint8_t*)s->base = b;
        return;
    }
    fputc(b, stdout);
}

uint8_t jinx_sport_read_byte(jinx_sport_t* s) {
    if (s && s->base) return *(volatile uint8_t*)s->base;
    int c = getchar();
    return (c == EOF) ? 0 : (uint8_t)c;
}

void jinx_ostream_int(int32_t val) {
    printf("%d", val);
    fflush(stdout);
}

void jinx_ostream_char(char c) {
    fputc(c, stdout);
    fflush(stdout);
}

void jinx_ostream_endl(void) {
    fputc('\n', stdout);
}

void jinx_ostream_flush(void) {
    fflush(stdout);
}

void jinx_ostream_slice(const char* ptr, int64_t len) {
    if (!ptr || len <= 0) return;
    write(STDOUT_FILENO, ptr, (size_t)len);
}

void jinx_istream_read_int(int32_t* out) {
    scanf("%d", out);
}

void jinx_istream_read_char(char* out) {
    scanf(" %c", out);
}

int64_t jinx_istream_read_buf(char *buf, int64_t cap) {
    if (!fgets(buf, (int)cap, stdin)) return 0;
    int64_t n = (int64_t)strlen(buf);
    if (n && buf[n-1] == '\n') buf[--n] = '\0';
    return n;
}

int jinx_strcmp(slice_char a, slice_char b) {
    int64_t n = a.len < b.len ? a.len : b.len;
    int r = memcmp(a.data, b.data, (size_t)n);
    if (r) return r;
    return (a.len > b.len) - (a.len < b.len);
}

void jinx_contract_fail(const char* msg, int64_t len) {
    fwrite(msg, 1, (size_t)len, stderr);
    fputc('\n', stderr);
}

void* jinx_reserve_open(const char* path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return NULL;
    return (void*)(intptr_t)(fd + 1);
}

int64_t jinx_reserve_refill(void* handle, void* buf, int64_t count) {
    if (!handle) return 0;
    int fd = (int)(intptr_t)handle - 1;
    ssize_t n = read(fd, buf, (size_t)count);
    return n > 0 ? (int64_t)n : 0;
}

void jinx_reserve_close(void* handle) {
    if (!handle) return;
    int fd = (int)(intptr_t)handle - 1;
    close(fd);
}

static void* jinx_thread_trampoline(void* raw) {
    jinx_thread_trampoline_args* args = (jinx_thread_trampoline_args*)raw;
    void (*fn)(void*) = args->fn;
    void* ctx = args->ctx;
    free(args);
    fn(ctx);
    return NULL;
}

void* jinx_thread_spawn(void (*fn)(void*), void* ctx) {
    pthread_t* th = (pthread_t*)malloc(sizeof(pthread_t));
    if (!th) return NULL;
    jinx_thread_trampoline_args* args = (jinx_thread_trampoline_args*)malloc(sizeof(jinx_thread_trampoline_args));
    if (!args) {
        free(th);
        return NULL;
    }
    args->fn = fn;
    args->ctx = ctx;
    if (pthread_create(th, NULL, jinx_thread_trampoline, args) != 0) {
        free(args);
        free(th);
        return NULL;
    }
    return (void*)th;
}

void jinx_thread_join(void* handle) {
    if (!handle) return;
    pthread_t* th = (pthread_t*)handle;
    pthread_join(*th, NULL);
    free(th);
}

typedef struct { void* base; uint32_t sample_rate; uint8_t channels; } jinx_spk_t;
typedef struct { void* base; int32_t x; int32_t y; uint8_t buttons; } jinx_mouse_t;
typedef struct { void* base; uint64_t mac; uint8_t link_up; } jinx_nic_t;
typedef struct { void* base; uint32_t width_bits; } jinx_pport_t;
typedef struct { void* base; uint32_t sample_rate; } jinx_mic_t;
typedef struct { void* base; int32_t width; int32_t height; } jinx_camera_t;

void jinx_spk_beep(jinx_spk_t* s, uint32_t freq, uint32_t ms) { (void)s; (void)freq; (void)ms; fputc('\a', stdout); fflush(stdout); }
int32_t jinx_mouse_poll(jinx_mouse_t* m) { (void)m; return 0; }
int32_t jinx_nic_is_up(jinx_nic_t* n) { return n ? (int32_t)n->link_up : 0; }
int32_t jinx_nic_has_packet(jinx_nic_t* n) { (void)n; return 0; }
void jinx_pport_write(jinx_pport_t* p, uint32_t mask) { if (p && p->base) *(volatile uint32_t*)p->base = mask; }
uint32_t jinx_pport_read(jinx_pport_t* p) { return (p && p->base) ? *(volatile uint32_t*)p->base : 0; }
int64_t jinx_mic_available(jinx_mic_t* m) { (void)m; return 0; }
int32_t jinx_camera_capture(jinx_camera_t* c) { (void)c; return 1; }