/* pdcsvc.so — PDC (policy) probe as LD_PRELOAD library.
 * Technique как у qnasvc: interpose qmi_client_send_msg_async; внутри создаём
 * свой PDC-клиент на реальных libqmi_cci/libqmiservices, шлём PDC-команды,
 * печатаем ответы hex'ом, exit(). Команды через /tmp/qnasvc.cmd (переиспользуем).
 *
 * Build:
 *   zig cc -target arm-linux-musleabi -shared -nostdlib -fPIC -O1 \
 *     -o pdcsvc.so pdcsvc.c -L. -l:libqmi_cci.so.1 -l:libqmiservices.so.1 \
 *     -Wl,--allow-shlib-undefined -Wl,-z,norelro -Wl,-z,lazy
 *   затем: clear e_flags 0x200 @ offset 36.
 *
 * Run: printf 's\n' > /tmp/qnasvc.cmd; LD_PRELOAD=/tmp/pdcsvc.so timeout 15 qmi_test_service_clnt_test_0000 </dev/null
 *   s = supported msgs (0x1e), g = get_selected (0x21 type 0),
 *   l = list_configs (0x23 type 0), d = get_default_info (0x29 type 0)
 */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

typedef struct { u32 a[16]; } qmi_service_info;

extern char pdc_qmi_idl_service_object_v01[2048];
extern int qmi_client_get_service_list(void *, qmi_service_info *, unsigned int *, unsigned int *);
static int (*volatile p_gs)(void *, qmi_service_info *, unsigned int *, unsigned int *) = qmi_client_get_service_list;
extern int qmi_client_init(const qmi_service_info *, void *, void *, void *, void *, void **);
static int (*volatile p_init)(const qmi_service_info *, void *, void *, void *, void *, void **) = qmi_client_init;
extern int qmi_client_notifier_init(void *, void *, void *, void *, void **);
static int (*volatile p_ninit)(void *, void *, void *, void *, void **) = qmi_client_notifier_init;
extern int qmi_client_send_msg_sync(void *, unsigned long, void *, unsigned int, void *, unsigned int, unsigned long);
static int (*volatile p_send)(void *, unsigned long, void *, unsigned int, void *, unsigned int, unsigned long) = qmi_client_send_msg_sync;

static long sc3(long n, long a, long b, long c) {
    register long r7 __asm__("r7") = n;
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}
static void wr(const char *s) { int n = 0; while (s[n]) n++; sc3(4, 2, (long)s, n); }
static void wh(unsigned long v) {
    char b[18]; int i = 18;
    b[--i] = '\n'; if (!v) b[--i] = '0';
    while (v && i > 1) { unsigned d = v & 15; b[--i] = d < 10 ? '0' + d : 'a' + d - 10; v >>= 4; }
    b[--i] = 'x'; b[--i] = '0';
    sc3(4, 2, (long)&b[i], 18 - i);
}
static void whex(const char *tag, const void *p, int len) {
    char line[520]; int i, o = 0;
    while (tag[o] && o < 500) { line[o] = tag[o]; o++; }
    for (i = 0; i < len && o < 508; i++) {
        unsigned char c = ((const u8 *)p)[i];
        line[o++] = (c >> 4) < 10 ? '0' + (c >> 4) : 'a' + (c >> 4) - 10;
        line[o++] = (c & 15) < 10 ? '0' + (c & 15) : 'a' + (c & 15) - 10;
    }
    line[o++] = '\n';
    sc3(4, 2, (long)line, o);
}
static void die(const char *m) { wr(m); wr("\n"); sc3(1, 1, 0, 0); for (;;) {} }

static int read_cmd(char *buf, int cap) {
    int fd = (int)sc3(5, (long)"/tmp/qnasvc.cmd", 0, 0);
    if (fd < 0) return -1;
    int n = (int)sc3(3, fd, (long)buf, cap - 1);
    sc3(6, fd, 0, 0);
    if (n <= 0) return -1;
    buf[n] = 0;
    return n;
}

int qmi_client_send_msg_async(void *handle, unsigned long msg_id, void *req, unsigned int req_len, void *resp, unsigned int resp_len, void *cb, void *cb_data, unsigned long timeout_ms) {
    static int done = 0;
    if (done) return 0;
    done = 1;
    char cmd[64];
    if (read_cmd(cmd, sizeof(cmd)) < 0) die("no /tmp/qnasvc.cmd");
    wr("cmd: "); wr(cmd);

    static qmi_service_info svc[8];
    void *cli = 0;
    unsigned int num = 0;
    int rc = p_gs(pdc_qmi_idl_service_object_v01, 0, 0, &num);
    wr("svc_list rc="); wh((unsigned long)rc); wr("num="); wh(num);
    if (!(rc == 0 && num >= 1)) die("no PDC service on modem");
    void *ntf = 0;
    rc = p_ninit(pdc_qmi_idl_service_object_v01, 0, 0, 0, &ntf);
    wr("notifier rc="); wh((unsigned long)rc);
    sc3(162, 1, 0, 0);
    unsigned int cap = 8, nout = 0;
    rc = p_gs(pdc_qmi_idl_service_object_v01, svc, &cap, &nout);
    wr("fill rc="); wh((unsigned long)rc); wr("nout="); wh(nout);
    rc = p_init(&svc[0], pdc_qmi_idl_service_object_v01, 0, 0, 0, &cli);
    wr("init rc="); wh((unsigned long)rc);
    if (!cli) die("no PDC client");

    if (cmd[0] == 's') {
        static u8 r[256];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x1e, 0, 0, r, sizeof(r), 8000);
        wr("supported rc="); wh((unsigned long)rc);
        whex("resp", r, 64);
    } else if (cmd[0] == 'g' || cmd[0] == 'l' || cmd[0] == 'd') {
        unsigned long mid = cmd[0] == 'g' ? 0x21 : cmd[0] == 'l' ? 0x23 : 0x29;
        u32 q = 0; /* config_type: 0 = ... */
        static u8 r[4096];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, mid, &q, sizeof(q), r, sizeof(r), 8000);
        wr("cmd rc="); wh((unsigned long)rc); wr("mid="); wh(mid);
        whex("resp", r, 256);
    } else if (cmd[0] >= '2' && cmd[0] <= '9') {
        /* формат: HH[t] где HH = hex msg id (22..2c), t = послать 4-байтный type */
        unsigned hv = 0;
        for (int i = 0; i < 2 && cmd[i]; i++) {
            char c = cmd[i];
            unsigned d = (c >= '0' && c <= '9') ? (unsigned)(c - '0') : (c >= 'a' && c <= 'f') ? (unsigned)(c - 'a' + 10) : 0;
            hv = hv * 16 + d;
        }
        unsigned long mid = hv;
        u32 q = 0;
        static u8 r[4096];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        int r2;
        if (cmd[2] == 't') r2 = p_send(cli, mid, &q, sizeof(q), r, sizeof(r), 8000);
        else r2 = p_send(cli, mid, 0, 0, r, sizeof(r), 8000);
        wr("mid "); wh(mid); wr(" rc "); wh((unsigned long)r2);
        whex("resp", r, 160);
    } else if (cmd[0] == 'f') {
        for (unsigned mid = 0x20; mid <= 0x40; mid++) {
            u32 q = 0;
            static u8 r[512];
            for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
            int r2 = p_send(cli, mid, &q, sizeof(q), r, sizeof(r), 3000);
            wr("mid "); wh(mid); wr(" rc "); wh((unsigned long)r2);
            if (r2 != -43 && r2 != -17) whex("  resp", r, 48);
        }
    } else {
        wr("unknown cmd\n");
    }
    sc3(1, 0, 0, 0);
    for (;;) {}
}
