/* Adding modules to the client. Needs COUNT: how many this file adds. */
#ifndef MODULE_ROOM
#define MODULE_ROOM 0xB0                                  /* a module and what stands before it: 0x10 bytes */
#endif
static void *g_table[COUNT][40], *g_ref_table[2];

static void keep(void *self) { (void)self; }              /* the client never frees its modules while it runs */

static uint32_t name_hash(const char *s) {
    uint32_t h = 0x811C9DC5u;
    while (*s) h = (h ^ (uint8_t)*s++) * 0x01000193u;
    return h;
}

static void condition(uint64_t cond[8], int done) {       /* "always shown", in the form settings want */
    typedef void *(*copy_fn)(void *, void *);
    typedef void (*drop_fn)(void *, uint8_t);
    if (!done) {
        for (int i = 0; i < 8; i++) cond[i] = 0;
        void *always = *(void **)(dll_base() + RVA_DEFAULT_COND);
        if (always) cond[7] = (uint64_t)(*(copy_fn **)always)[0](always, cond);
    } else if (cond[7]) {
        void *copy = (void *)cond[7];
        (*(drop_fn **)copy)[4](copy, copy != (void *)cond);
    }
}

static void add_bool(uint8_t *mod, uint32_t off, const char *name, const char *tip, uint8_t value) {
    Str a, b;
    uint64_t cond[8];
    make_str(&a, name);
    make_str(&b, tip);
    mod[off] = value;
    condition(cond, 0);
    typedef void (*fn)(void *, Str *, Str *, uint8_t *, uint8_t, void *);
    CALL(fn, RVA_REG_BOOL)(mod, &a, &b, mod + off, value, cond);
    condition(cond, 1);
}

static void add_float(uint8_t *mod, uint32_t off, const char *name, const char *tip, float value, float low, float high) {
    Str a, b;
    uint64_t cond[8];
    make_str(&a, name);
    make_str(&b, tip);
    F32(mod, off) = value;
    condition(cond, 0);
    typedef void (*fn)(void *, Str *, Str *, float *, float, float, float, void *);
    CALL(fn, RVA_REG_FLOAT)(mod, &a, &b, (float *)(mod + off), value, low, high, cond);
    condition(cond, 1);
}

static uint8_t *add_module(uint8_t *manager, int which, int category, const char *plain, const char *tip, name_fn name, void *tick,
                           void *stop, void *draw) {
    uint8_t *base = dll_base();
    typedef void *(*new_fn)(uint64_t);
    new_fn make = CALL(new_fn, RVA_OPERATOR_NEW);
    uint8_t *control = make(MODULE_ROOM);
    if (!control) return 0;
    for (int i = 0; i < MODULE_ROOM; i++) ((volatile uint8_t *)control)[i] = 0;
    void *volatile *ref = g_ref_table;
    ref[0] = ref[1] = (void *)keep;
    *(void **)control = g_ref_table;
    U64(control, 8) = 0x0000006400000064ull;
    uint8_t *mod = control + 0x10;

    Str words;
    make_str(&words, tip);
    typedef void (*ctor_fn)(void *, int, int, Str *);
    CALL(ctor_fn, RVA_IMODULE_CTOR)(mod, 0, category, &words);
    void *volatile *vt = g_table[which];
    void **plain_vt = (void **)(base + RVA_PLAIN_VTABLE);
    for (int i = 0; i < 40; i++) vt[i] = i < 36 ? plain_vt[i] : (void *)(base + RVA_DO_NOTHING);
    vt[0x08 / 8] = (void *)name;
    vt[0x40 / 8] = tick;
    vt[0x58 / 8] = vt[0x60 / 8] = stop;                    /* start and stop both begin afresh */
    if (draw) vt[0x78 / 8] = draw;
    *(void **)mod = g_table[which];

    /* std::map<uint32_t, std::shared_ptr<IModule>>: find the place, then let the client link the node in */
    uint32_t hash = name_hash(plain);
    uint8_t *head = *(uint8_t **)manager, *at = PTR(head, 8), *parent = head;
    int left = 0;
    while (!U8(at, 0x19)) {
        uint32_t key = U32(at, 0x20);
        if (key == hash) return 0;
        parent = at;
        left = key > hash;
        at = left ? PTR(at, 0) : PTR(at, 0x10);
    }
    uint8_t *node = make(0x38);
    if (!node) return 0;
    PTR(node, 0) = PTR(node, 8) = PTR(node, 0x10) = head;
    *(uint16_t *)(node + 0x18) = 0;
    U64(node, 0x20) = hash;
    PTR(node, 0x28) = mod;
    PTR(node, 0x30) = control;
    struct { uint8_t *parent; uint32_t left, pad; } place = {parent, (uint32_t)left, 0};
    typedef void *(*insert_fn)(void *, void *, void *);
    CALL(insert_fn, RVA_RBTREE_INSERT)(manager, &place, node);
    Shared shared = {mod, control};
    typedef void (*second_fn)(void *, uint32_t *, Shared *);
    CALL(second_fn, RVA_MAP2_INSERT)(manager + 0x20, &hash, &shared);
    return mod;
}

/* what a module does when you attack something, and with the movement keys */
static void listen(int which, void *attack, void *move) {
    void *volatile *vt = g_table[which];
    if (attack) vt[0x68 / 8] = attack;
    if (move) vt[0x88 / 8] = move;
}
