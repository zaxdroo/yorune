/*
 * Loading the client a second time without restarting the game. Included by clickgui_sidebar_26_71.c.
 *
 * The client keeps two lists of its own in the game's entity registry. They stay there when it is removed, still
 * pointing at the function table and type description that went with it: give them this client's.
 */
#define RVA_STORAGE_TABLE   0x318A40u
#define RVA_ONCE_BEGIN      0x2BE590u
#define RVA_ONCE_DONE       0x2BE670u
#define OFF_STORAGE_INFO    0x38u

typedef struct { uint32_t once, info, describe; } StorageKind;
static const StorageKind g_storage_kinds[2] = { { 0x3B8910u, 0x3B88F8u, 0x099BC0u }, { 0x3D5AA0u, 0x3D5A88u, 0x1CAD30u } };

void *adopt_storage(uint8_t *storage, int which) {
    typedef void (*step_fn)(void *);
    uint8_t *base = get_dll_base(), *ours = base + RVA_STORAGE_TABLE, *has = *(uint8_t **)storage;
    if (has == ours) return storage;
    uint8_t *game = (uint8_t *)(*(get_mod_w_fn *)(base + RVA_IAT_GETMODHANDLEW))((const uint16_t *)0);
    uint32_t size = *(uint32_t *)(game + *(uint32_t *)(game + 0x3C) + 0x50);
    if (has >= game && has < game + size) return storage;                       /* the game made this one */
    const StorageKind *k = &g_storage_kinds[which];
    ((step_fn)(base + RVA_ONCE_BEGIN))(base + k->once);
    if (*(uint32_t *)(base + k->once) == 0xFFFFFFFFu) {
        ((step_fn)(base + k->describe))(base + k->info);
        ((step_fn)(base + RVA_ONCE_DONE))(base + k->once);
    }
    *(uint8_t **)(storage + OFF_STORAGE_INFO) = base + k->info;
    *(uint8_t **)storage = ours;
    return storage;
}

/* Where the client has found a list: rax is its entry. Ends the way both of those functions end. */
#define FOUND(name, which) __attribute__((naked)) void name(void) { __asm__( \
    "movq 0x10(%rax), %rcx\n movl $" #which ", %edx\n call adopt_storage\n" \
    "addq $0x68, %rsp\n popq %rbx\n popq %rdi\n popq %rsi\n popq %rbp\n ret\n"); }
FOUND(found_storage_1, 0)
FOUND(found_storage_2, 1)
