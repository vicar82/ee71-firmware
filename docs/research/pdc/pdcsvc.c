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

static void ind_cb(void *handle, unsigned long msg_id, void *buf, unsigned int len, void *cb_data) {
    (void)handle; (void)cb_data;
    /* одна атомарная строка, чтобы не рвать вывод с main-потоком */
    char line[420]; int o = 0;
    const char *t1 = "IND id=";
    while (t1[o]) { line[o] = t1[o]; o++; }
    char tmp[12]; int ti = 12; unsigned long v = msg_id;
    if (!v) tmp[--ti] = '0';
    while (v && ti > 1) { unsigned d = v & 15; tmp[--ti] = d < 10 ? '0' + d : 'a' + d - 10; v >>= 4; }
    tmp[--ti] = 'x'; tmp[--ti] = '0';
    while (ti < 12) line[o++] = tmp[ti++];
    line[o++] = ' '; line[o++] = 'l'; line[o++] = 'e'; line[o++] = 'n'; line[o++] = '=';
    ti = 12; v = len; if (!v) tmp[--ti] = '0';
    while (v && ti > 1) { unsigned d = v & 15; tmp[--ti] = d < 10 ? '0' + d : 'a' + d - 10; v >>= 4; }
    tmp[--ti] = 'x'; tmp[--ti] = '0';
    while (ti < 12) line[o++] = tmp[ti++];
    line[o++] = ' ';
    const u8 *p = (const u8 *)buf;
    unsigned show = len < 120 ? len : 120;
    for (unsigned i = 0; i < show && o < 400; i++) {
        unsigned char c = p[i];
        line[o++] = (c >> 4) < 10 ? '0' + (c >> 4) : 'a' + (c >> 4) - 10;
        line[o++] = (c & 15) < 10 ? '0' + (c & 15) : 'a' + (c & 15) - 10;
    }
    line[o++] = '\n';
    sc3(4, 2, (long)line, o);
}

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
    rc = p_init(&svc[0], pdc_qmi_idl_service_object_v01, ind_cb, 0, 0, &cli);
    wr("init rc="); wh((unsigned long)rc);
    if (!cli) die("no PDC client");

    if (cmd[0] == 'T') {
        /* сквозной тест: indreg -> load -> ждём IND -> activate -> ждём IND -> list -> getsel */
        static u8 r[3320];
        u8 q0[2] = {1, 1};
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x20, q0, sizeof(q0), r, 32, 8000);
        wr("T.indreg rc="); wh((unsigned long)rc); whex("r", r, 12);
        { long s = 2; sc3(162, 1, (long)&s, 0); }
        int fd = (int)sc3(5, (long)"/tmp/pdc_cfg.bin", 0, 0);
        if (fd < 0) die("no /tmp/pdc_cfg.bin");
        static u8 q[32924];
        for (unsigned i = 0; i < sizeof(q); i++) q[i] = 0;
        int n = (int)sc3(3, fd, (long)(q + 140), 32768);
        sc3(6, fd, 0, 0);
        if (n <= 0) die("cfg read fail");
        *(u32 *)(q + 0) = 1;
        *(u32 *)(q + 4) = 4;
        q[8] = 0x03; q[9] = 0x22; q[10] = 0x01; q[11] = 0x77;
        *(u32 *)(q + 132) = (u32)n;
        *(u32 *)(q + 136) = (u32)n;
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x26, q, sizeof(q), r, 32, 15000);
        wr("T.load rc="); wh((unsigned long)rc); whex("r", r, 12);
        wr("T.sleep8");
        { long s = 60; sc3(162, 1, (long)&s, 0); }
        wr("T.wake");
        u8 qa[144]; for (int i = 0; i < 144; i++) qa[i] = 0;
        *(u32 *)(qa + 0) = 1;
        qa[4] = 1; *(u32 *)(qa + 8) = 4;
        qa[12] = 1; *(u32 *)(qa + 16) = 4;
        qa[20] = 0x03; qa[21] = 0x22; qa[22] = 0x01; qa[23] = 0x77;
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x25, qa, sizeof(qa), r, 32, 8000);
        wr("T.act rc="); wh((unsigned long)rc); whex("r", r, 12);
        wr("T.sleep6");
        { long s = 12; sc3(162, 1, (long)&s, 0); }
        wr("T.wake2");
        u8 ql[16] = {1,0,0,0, 1,0,0,0, 0,0,0,0, 0,0,0,0};
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x24, ql, sizeof(ql), r, sizeof(r), 8000);
        wr("T.list rc="); wh((unsigned long)rc); whex("r", r, 256);
        u8 qg[20]; for (int i = 0; i < 20; i++) qg[i] = 0;
        *(u32 *)qg = 1;
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x22, qg, sizeof(qg), r, 64, 8000);
        wr("T.getsel rc="); wh((unsigned long)rc); whex("r", r, 64);
    } else if (cmd[0] == 's') {
        static u8 r[256];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x1e, 0, 0, r, sizeof(r), 8000);
        wr("supported rc="); wh((unsigned long)rc);
        whex("resp", r, 64);
    } else if (cmd[0] == 'D') {
        /* NAS 0x37 (80B): e4@0, u16@4, e4@8, u16[32]@16 len@12 */
        extern char nas_qmi_idl_service_object_v01[];
        static qmi_service_info nsvc[4];
        void *nas = 0; unsigned int nnum = 0;
        int nrc = p_gs(nas_qmi_idl_service_object_v01, 0, 0, &nnum);
        if (nrc == 0 && nnum >= 1) {
            unsigned int cap = 4, nout = 0;
            p_gs(nas_qmi_idl_service_object_v01, nsvc, &cap, &nout);
            nrc = p_init(&nsvc[0], nas_qmi_idl_service_object_v01, 0, 0, 0, &nas);
        }
        if (nas) {
            static u8 q[80];
            for (int i = 0; i < 80; i++) q[i] = 0;
            /* cmd: "D aabb" — aa=hex e4@0, bb=hex u16@4 ; "D t<x> b<b1,b2..>" не делаем — только база */
            { const char *s = cmd + 1; while (*s == ' ') s++;
              if (s[0] == '1') { *(u32 *)q = 1; }                    /* e4@0=1 */
              else if (s[0] == '2') { *(u32 *)q = 1; *(u32 *)(q+12) = 2; *(u16 *)(q+16) = 0x15; *(u16 *)(q+18) = 0x16; }
              else if (s[0] == '3') { *(u32 *)q = 2; *(u32 *)(q+12) = 3; *(u16 *)(q+16) = 0x11; *(u16 *)(q+18) = 0x12; *(u16 *)(q+20) = 0x13; }
            }
            static u8 r[256];
            for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
            int rc = p_send(nas, 0x37, q, 80, r, sizeof(r), 8000);
            wr("D.set rc="); wh((unsigned long)rc);
            whex("D.resp", r, 64);
        }
    } else if (cmd[0] == 'F') {
        /* NAS set_syspref: mode (u16@28 valid@24) + band_pref (u64@40 valid@32).
           cmd: "F <mode_hex> h<bandmask_hex>" */
        extern char nas_qmi_idl_service_object_v01[];
        static qmi_service_info nsvc[4];
        void *nas = 0; unsigned int nnum = 0;
        int nrc = p_gs(nas_qmi_idl_service_object_v01, 0, 0, &nnum);
        if (nrc == 0 && nnum >= 1) {
            unsigned int cap = 4, nout = 0;
            p_gs(nas_qmi_idl_service_object_v01, nsvc, &cap, &nout);
            nrc = p_init(&nsvc[0], nas_qmi_idl_service_object_v01, 0, 0, 0, &nas);
        }
        if (nas) {
            const char *p = cmd + 1; unsigned mode = 0; unsigned long long mask = 0;
            while (*p == ' ') p++;
            while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f')) { unsigned d = (*p <= '9') ? (*p - '0') : (*p - 'a' + 10); mode = mode * 16 + d; p++; }
            while (*p == ' ') p++;
            if (p[0] == 'h') { p++; while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f')) { unsigned d = (*p <= '9') ? (*p - '0') : (*p - 'a' + 10); mask = mask * 16 + d; p++; } }
            static u8 q[376];
            for (int i = 0; i < 376; i++) q[i] = 0;
            q[24] = 1; *(u16 *)(q + 28) = (u16)mode;
            q[32] = 1; *(u64 *)(q + 40) = mask;
            /* опции: s=srv_domain(TLV0x16 u8@52 valid@48)=1, d=duration(TLV0x10 u8@1 valid@0)=1 */
            { for (const char *o = p; *o; o++) {
                if (*o == 's') { q[48] = 1; q[52] = 1; }
                if (*o == 'd') { q[0] = 1; q[1] = 1; }
            } }
            static u8 r[64];
            for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
            int rc = p_send(nas, 0x33, q, 376, r, sizeof(r), 8000);
            wr("F.set rc="); wh((unsigned long)rc);
            whex("F.resp", r, 12);
        }
    } else if (cmd[0] == 'E') {
        /* NAS set_syspref: ТОЛЬКО band_pref (TLV 0x15, valid@32, u64@40), без mode */
        extern char nas_qmi_idl_service_object_v01[];
        static qmi_service_info nsvc[4];
        void *nas = 0; unsigned int nnum = 0;
        int nrc = p_gs(nas_qmi_idl_service_object_v01, 0, 0, &nnum);
        if (nrc == 0 && nnum >= 1) {
            unsigned int cap = 4, nout = 0;
            p_gs(nas_qmi_idl_service_object_v01, nsvc, &cap, &nout);
            nrc = p_init(&nsvc[0], nas_qmi_idl_service_object_v01, 0, 0, 0, &nas);
        }
        if (nas) {
            unsigned long long mask = 0;
            { const char *p = cmd + 1; while (*p == ' ') p++;
              if (p[0] == 'h') { p++; while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f')) { unsigned d = (*p <= '9') ? (*p - '0') : (*p - 'a' + 10); mask = mask * 16 + d; p++; } } }
            static u8 q[376];
            for (int i = 0; i < 376; i++) q[i] = 0;
            q[32] = 1; *(u64 *)(q + 40) = mask;
            static u8 r[64];
            for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
            int rc = p_send(nas, 0x33, q, 376, r, sizeof(r), 8000);
            wr("E.set rc="); wh((unsigned long)rc);
            whex("E.resp", r, 12);
        }
    } else if (cmd[0] == 'C') {
        /* NAS set_syspref (0x33): ТОЛЬКО lte_band (TLV 0x12, valid@6, u64@8) */
        extern char nas_qmi_idl_service_object_v01[];
        static qmi_service_info nsvc[4];
        void *nas = 0; unsigned int nnum = 0;
        int nrc = p_gs(nas_qmi_idl_service_object_v01, 0, 0, &nnum);
        if (nrc == 0 && nnum >= 1) {
            unsigned int cap = 4, nout = 0;
            p_gs(nas_qmi_idl_service_object_v01, nsvc, &cap, &nout);
            nrc = p_init(&nsvc[0], nas_qmi_idl_service_object_v01, 0, 0, 0, &nas);
        }
        if (nas) {
            unsigned long long mask = 0;
            { const char *p = cmd + 1; while (*p == ' ') p++;
              if (p[0] == 'h') { p++; while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f')) { unsigned d = (*p <= '9') ? (*p - '0') : (*p - 'a' + 10); mask = mask * 16 + d; p++; } } }
            static u8 q[376];
            for (int i = 0; i < 376; i++) q[i] = 0;
            q[6] = 1; *(u64 *)(q + 8) = mask;
            static u8 r[128];
            for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
            int rc = p_send(nas, 0x33, q, 376, r, sizeof(r), 8000);
            wr("C.set rc="); wh((unsigned long)rc);
            whex("C.resp", r, 16);
        }
    } else if (cmd[0] == 'B') {
        /* NAS set_syspref (0x33) 376B: mode_pref valid@24 u16@28=0x3f, band_pref valid@32 u64@40=mask */
        extern char nas_qmi_idl_service_object_v01[];
        static qmi_service_info nsvc[4];
        void *nas = 0; unsigned int nnum = 0;
        int nrc = p_gs(nas_qmi_idl_service_object_v01, 0, 0, &nnum);
        wr("nas svc rc="); wh((unsigned long)nrc);
        if (nrc == 0 && nnum >= 1) {
            unsigned int cap = 4, nout = 0;
            p_gs(nas_qmi_idl_service_object_v01, nsvc, &cap, &nout);
            nrc = p_init(&nsvc[0], nas_qmi_idl_service_object_v01, 0, 0, 0, &nas);
            wr("nas init rc="); wh((unsigned long)nrc);
        }
        if (nas) {
            static u8 q[376];
            for (int i = 0; i < 376; i++) q[i] = 0;
            unsigned long long mask = 0;
            { const char *p = cmd + 1; while (*p == ' ') p++;
              if (p[0] == 'h') { p++; while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f')) { unsigned d = (*p <= '9') ? (*p - '0') : (*p - 'a' + 10); mask = mask * 16 + d; p++; } } }
            q[24] = 1; *(u16 *)(q + 28) = 0x3f;      /* mode_pref */
            q[32] = 1; *(u64 *)(q + 40) = mask;      /* band_pref */
            static u8 r[128];
            for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
            int rc = p_send(nas, 0x33, q, 376, r, sizeof(r), 8000);
            wr("B.set rc="); wh((unsigned long)rc);
            whex("B.resp", r, 24);
        }
    } else if (cmd[0] == 'S' || cmd[0] == 'V') {
        /* NAS: S = пробег get-сообщений 0x20-0x30 пустым req; V = только 0x34 */
        extern char nas_qmi_idl_service_object_v01[];
        static qmi_service_info nsvc[4];
        void *nas = 0; unsigned int nnum = 0;
        int nrc = p_gs(nas_qmi_idl_service_object_v01, 0, 0, &nnum);
        wr("nas svc rc="); wh((unsigned long)nrc); wr("num="); wh(nnum);
        if (nrc == 0 && nnum >= 1) {
            unsigned int cap = 4, nout = 0;
            nrc = p_gs(nas_qmi_idl_service_object_v01, nsvc, &cap, &nout);
            nrc = p_init(&nsvc[0], nas_qmi_idl_service_object_v01, 0, 0, 0, &nas);
            wr("nas init rc="); wh((unsigned long)nrc);
        }
        if (nas) {
            unsigned lo = cmd[0] == 'V' ? 0x34 : 0x20, hi = cmd[0] == 'V' ? 0x34 : 0x40;
            for (unsigned id = lo; id <= hi; id++) {
                static u8 r[1024];
                for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
                int rc2 = p_send(nas, id, 0, 0, r, sizeof(r), 3000);
                if (rc2 == 0) {
                    wr("NAS 0x"); wh(id); whex("resp", r, 96);
                }
            }
            wr("S done\n");
        }
    } else if (cmd[0] == 'i') {
        /* 0x20: indication register. struct: u8 valid@0, u8 report@1 */
        u8 q[2] = {1, 1};
        static u8 r[64];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x20, q, sizeof(q), r, sizeof(r), 8000);
        wr("indreg rc="); wh((unsigned long)rc);
        whex("resp", r, 16);
    } else if (cmd[0] == 'g') {
        /* 0x22: get_selected. struct: u32 type@0, valid16@4, u32@8, valid17@12, u32@16 */
        u8 q[20]; for (int i = 0; i < 20; i++) q[i] = 0;
        *(u32 *)q = 1; /* config_type = sw */
        static u8 r[64];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x22, q, sizeof(q), r, sizeof(r), 8000);
        wr("getsel rc="); wh((unsigned long)rc);
        whex("resp", r, 32);
    } else if (cmd[0] == 'l') {
        /* 0x24: list. struct: valid16@0, u32 type@4, valid17@8, u32@12 */
        u8 q[16] = {1,0,0,0, 1,0,0,0, 0,0,0,0, 0,0,0,0};
        static u8 r[3320];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x24, q, sizeof(q), r, sizeof(r), 8000);
        wr("list rc="); wh((unsigned long)rc);
        whex("resp", r, 256);
    } else if (cmd[0] == 'm') {
        /* 0x24 list, subscription slot present */
        u8 q[16] = {1,0,0,0, 1,0,0,0, 1,0,0,0, 0,0,0,0};
        static u8 r[3320];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x24, q, sizeof(q), r, sizeof(r), 8000);
        wr("list+slot rc="); wh((unsigned long)rc);
        whex("resp", r, 256);
    } else if (cmd[0] == 'M') {
        /* 0x24 list, config_type=0 (hw) */
        u8 q[16] = {1,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0};
        static u8 r[3320];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x24, q, sizeof(q), r, sizeof(r), 8000);
        wr("list hw rc="); wh((unsigned long)rc);
        whex("resp", r, 256);
    } else if (cmd[0] == 'y' || cmd[0] == 'Y') {
        /* дискриминационный тест: y = наш blob с type=0, Y = мусор 16 байт */
        static u8 q[32924];
        for (unsigned i = 0; i < sizeof(q); i++) q[i] = 0;
        int n = 16;
        if (cmd[0] == 'y') {
            int fd = (int)sc3(5, (long)"/tmp/pdc_cfg.bin", 0, 0);
            if (fd < 0) die("no cfg");
            n = (int)sc3(3, fd, (long)(q + 140), 32768);
            sc3(6, fd, 0, 0);
        }
        *(u32 *)(q + 0) = 0;         /* config_type = 0 */
        *(u32 *)(q + 4) = 4;
        q[8] = 0x03; q[9] = 0x22; q[10] = 0x01; q[11] = 0x77;
        *(u32 *)(q + 132) = (u32)n;
        *(u32 *)(q + 136) = (u32)n;
        static u8 r[3320];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x26, q, sizeof(q), r, 32, 15000);
        wr("yload rc="); wh((unsigned long)rc); whex("r", r, 12);
        { long s = 15; sc3(162, 1, (long)&s, 0); }
        wr("y.wake");
    } else if (cmd[0] == 'L') {
        /* 0x26: load config из /tmp/pdc_cfg.bin */
        int fd = (int)sc3(5, (long)"/tmp/pdc_cfg.bin", 0, 0);
        if (fd < 0) die("no /tmp/pdc_cfg.bin");
        static u8 q[32924];
        for (unsigned i = 0; i < sizeof(q); i++) q[i] = 0;
        int n = (int)sc3(3, fd, (long)(q + 140), 32768);
        sc3(6, fd, 0, 0);
        if (n <= 0) die("cfg read fail");
        *(u32 *)(q + 0) = 1;         /* config_type = sw */
        *(u32 *)(q + 4) = 4;         /* config_id_len */
        q[8] = 0x03; q[9] = 0x22; q[10] = 0x01; q[11] = 0x77; /* id = version */
        *(u32 *)(q + 132) = (u32)n;  /* file_len (mandatory tlv) */
        *(u32 *)(q + 136) = (u32)n;  /* array len field */
        static u8 r[64];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, 0x26, q, sizeof(q), r, sizeof(r), 15000);
        wr("load rc="); wh((unsigned long)rc); wr("file_len="); wh((unsigned long)n);
        whex("resp", r, 16);
    } else if (cmd[0] == 'a' || cmd[0] == 'b' || cmd[0] == 'c' || cmd[0] == 'e') {
        /* activate-кандидаты: a=0x25 {type,id_len,id} c=144,
           b=0x2b {type,u32,u32} c=20, c=0x2a {type,u32} c=12, e=0x29 {type,u32} c=12 */
        unsigned long mid = cmd[0] == 'a' ? 0x25 : cmd[0] == 'b' ? 0x2b : cmd[0] == 'c' ? 0x2a : 0x29;
        unsigned long csz = cmd[0] == 'a' ? 144 : cmd[0] == 'b' ? 20 : 12;
        static u8 q[148]; for (int i = 0; i < 148; i++) q[i] = 0;
        *(u32 *)(q + 0) = 1;                 /* type = sw */
        if (cmd[0] == 'a') {
            q[4] = 1; *(u32 *)(q + 8) = 4;   /* id_len present */
            q[12] = 1; *(u32 *)(q + 16) = 4; /* id array present */
            q[20] = 0x03; q[21] = 0x22; q[22] = 0x01; q[23] = 0x77;
        }
        static u8 r[64];
        for (unsigned i = 0; i < sizeof(r); i++) r[i] = 0;
        rc = p_send(cli, mid, q, csz, r, sizeof(r), 8000);
        wr("act mid="); wh(mid); wr(" rc="); wh((unsigned long)rc);
        whex("resp", r, 16);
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
