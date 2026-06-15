#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define CPU_CORE_COUNT 4
#define ARENA_COUNT (CPU_CORE_COUNT * 2)
#define BIN_COUNT 4
#define TCACHE_MAX_ITEMS 8
#define EXTENT_SIZE 4096
#define ALIGNMENT 8
#define ALIGN(size) (((size) + (ALIGNMENT - 1)) & ~(ALIGNMENT - 1))

#define PROT_READ  0x1
#define PROT_WRITE 0x2
#define MAP_PRIVATE 0x02
#define MAP_ANONYMOUS 0x20
#define MREMAP_MAYMOVE 0x1

extern void* sys_brk(void* addr);
extern void* sys_mmap(void* addr, size_t len, int prot, int flags, int fd, uint64_t off);
extern int sys_munmap(void* addr, size_t len);
extern void* sys_mremap(void* old_addr, size_t old_size, size_t new_size, int flags);
extern long sys_write(int fd, const void *buf, size_t count);
extern void atomic_spinlock_lock(volatile int *lock);
extern void atomic_spinlock_unlock(volatile int *lock);

static const size_t size_classes[BIN_COUNT] = {16, 32, 64, 128};

struct tcache_bin {
    void *avail[TCACHE_MAX_ITEMS];
    unsigned int count;
};

struct thread_cache {
    struct tcache_bin bins[BIN_COUNT];
};

struct slab_meta {
    size_t size_class;
    uint32_t bitmap;
    void *mem_start;
    struct slab_meta *next;
};

struct arena {
    int lock; 
    struct slab_meta *slabs[BIN_COUNT];
    size_t total_mapped;
};

struct large_meta {
    size_t map_size;
    uint64_t magic;
};

#define LARGE_MAGIC 0xDEADC0DEFCFFFFFF
#define LARGE_META_SIZE ALIGN(sizeof(struct large_meta))

static struct arena arenas[ARENA_COUNT];
static __thread struct thread_cache tcache = {0};
static __thread unsigned int thread_arena_id = 0xFFFFFFFF;
static __thread bool thread_initialized = false;
static bool is_initialized = false;

void* bfmalloc(size_t size);
void bffree(void *ptr);
static int get_bin_index(size_t size);

static void internal_print_string(const char *str) {
    size_t len = 0;
    while (str[len]) len++;
    sys_write(1, str, len);
}

static void internal_print_num(size_t num) {
    char buf[24];
    int i = 22;
    buf[23] = '\0';
    if (num == 0) {
        buf[i--] = '0';
    } else {
        while (num > 0 && i >= 0) {
            buf[i--] = (char)('0' + (num % 10));
            num /= 10;
        }
    }
    internal_print_string(&buf[i + 1]);
}

static void* internal_memset(void *s, int c, size_t n) {
    unsigned char *p = s;
    while (n--) *p++ = (unsigned char)c;
    return s;
}

static void* internal_memcpy(void *dest, const void *src, size_t n) {
    unsigned char *d = dest;
    const unsigned char *s = src;
    while (n--) *d++ = *s++;
    return dest;
}

static void* allocate_system_extent(size_t size, struct arena *arena) {
    void *current_break = sys_brk(NULL);
    if (current_break == (void *)-1) return NULL;
    
    size_t aligned_size = (size + (EXTENT_SIZE - 1)) & ~(EXTENT_SIZE - 1);
    void *new_break = (void *)((uintptr_t)current_break + aligned_size);
    
    if (sys_brk(new_break) == (void *)-1) return NULL;
    
    if (arena) {
        arena->total_mapped += aligned_size;
    }
    return current_break;
}

static void init_jemalloc_style(void) {
    for (int i = 0; i < ARENA_COUNT; i++) {
        arenas[i].lock = 0;
        arenas[i].total_mapped = 0;
        for (int j = 0; j < BIN_COUNT; j++) {
            arenas[i].slabs[j] = NULL;
        }
    }
    is_initialized = true;
}

static void init_thread_runtime(void) {
    uintptr_t thread_sp;
    __asm__ volatile("movq %%rsp, %0" : "=r"(thread_sp));
    thread_arena_id = (unsigned int)((thread_sp >> 12) % ARENA_COUNT);
    thread_initialized = true;
}

static int get_bin_index(size_t size) {
    for (int i = 0; i < BIN_COUNT; i++) {
        if (size <= size_classes[i]) return i;
    }
    return -1;
}

static struct slab_meta* create_new_slab(size_t size_class, struct arena *arena) {
    void *raw_mem = allocate_system_extent(EXTENT_SIZE, arena);
    if (!raw_mem) return NULL;

    struct slab_meta *slab = (struct slab_meta *)raw_mem;
    slab->size_class = size_class;
    slab->bitmap = 0; 
    slab->next = NULL;
    
    size_t meta_reserve = ALIGN(sizeof(struct slab_meta));
    slab->mem_start = (void *)((uintptr_t)raw_mem + meta_reserve);
    return slab;
}

static void* allocate_from_arena(struct arena *arena, int bin_idx) {
    atomic_spinlock_lock(&arena->lock);

    struct slab_meta *slab = arena->slabs[bin_idx];
    struct slab_meta *prev = NULL;
    
    while (slab) {
        size_t max_slots = (EXTENT_SIZE - ALIGN(sizeof(struct slab_meta))) / size_classes[bin_idx];
        if (max_slots > 32) max_slots = 32;

        for (size_t i = 0; i < max_slots; i++) {
            if (!(slab->bitmap & (1U << i))) {
                slab->bitmap |= (1U << i);
                atomic_spinlock_unlock(&arena->lock);
                return (void *)((uintptr_t)slab->mem_start + (i * size_classes[bin_idx]));
            }
        }
        prev = slab;
        slab = slab->next;
    }

    struct slab_meta *new_slab = create_new_slab(size_classes[bin_idx], arena);
    if (!new_slab) {
        atomic_spinlock_unlock(&arena->lock);
        return NULL;
    }

    if (prev) {
        prev->next = new_slab;
    } else {
        arena->slabs[bin_idx] = new_slab;
    }

    new_slab->bitmap |= (1U << 0);
    atomic_spinlock_unlock(&arena->lock);
    return new_slab->mem_start;
}

void* bfmalloc(size_t size) {
    if (size == 0) return NULL;
    if (!is_initialized) init_jemalloc_style();
    if (!thread_initialized) init_thread_runtime();

    int bin_idx = get_bin_index(size);

    if (bin_idx != -1) {
        struct tcache_bin *tbin = &tcache.bins[bin_idx];
        if (tbin->count > 0) {
            tbin->count--;
            return tbin->avail[tbin->count];
        }

        struct arena *assigned_arena = &arenas[thread_arena_id];
        return allocate_from_arena(assigned_arena, bin_idx);
    }

    size_t total_large_size = LARGE_META_SIZE + size;
    size_t page_aligned_size = (total_large_size + (EXTENT_SIZE - 1)) & ~(EXTENT_SIZE - 1);

    void *mapped = sys_mmap(NULL, page_aligned_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mapped == (void *)-1) return NULL;

    struct large_meta *meta = (struct large_meta *)mapped;
    meta->map_size = page_aligned_size;
    meta->magic = LARGE_MAGIC;

    return (void *)((uintptr_t)mapped + LARGE_META_SIZE);
}

void bffree(void *ptr) {
    if (!ptr) return;
    if (!thread_initialized) init_thread_runtime();

    struct large_meta *possible_large_meta = (struct large_meta *)((uintptr_t)ptr - LARGE_META_SIZE);
    if (possible_large_meta->magic == LARGE_MAGIC) {
        sys_munmap((void *)possible_large_meta, possible_large_meta->map_size);
        return;
    }

    uintptr_t ptr_val = (uintptr_t)ptr;
    uintptr_t extent_base = ptr_val & ~(EXTENT_SIZE - 1);
    struct slab_meta *slab = (struct slab_meta *)extent_base;

    int bin_idx = get_bin_index(slab->size_class);
    if (bin_idx != -1) {
        struct tcache_bin *tbin = &tcache.bins[bin_idx];
        if (tbin->count < TCACHE_MAX_ITEMS) {
            tbin->avail[tbin->count] = ptr;
            tbin->count++;
            return;
        }

        struct arena *assigned_arena = &arenas[thread_arena_id];
        atomic_spinlock_lock(&assigned_arena->lock);
        
        uintptr_t offset = ptr_val - (uintptr_t)slab->mem_start;
        unsigned int slot = offset / slab->size_class;
        slab->bitmap &= ~(1U << slot);
        
        atomic_spinlock_unlock(&assigned_arena->lock);
        return;
    }
}

void* bfcalloc(size_t num, size_t size) {
    if (num == 0 || size == 0) return NULL;
    size_t total_size = num * size;
    if (size != total_size / num) return NULL; 

    void *ptr = bfmalloc(total_size);
    if (!ptr) return NULL;

    internal_memset(ptr, 0, total_size);
    return ptr;
}

void* bfrealloc(void *ptr, size_t size) {
    if (!ptr) return bfmalloc(size);
    if (size == 0) {
        bffree(ptr);
        return NULL;
    }

    struct large_meta *possible_large_meta = (struct large_meta *)((uintptr_t)ptr - LARGE_META_SIZE);
    if (possible_large_meta->magic == LARGE_MAGIC) {
        size_t total_large_size = LARGE_META_SIZE + size;
        size_t page_aligned_size = (total_large_size + (EXTENT_SIZE - 1)) & ~(EXTENT_SIZE - 1);

        if (page_aligned_size == possible_large_meta->map_size) {
            return ptr; 
        }

        void *remapped = sys_mremap((void *)possible_large_meta, possible_large_meta->map_size, page_aligned_size, MREMAP_MAYMOVE);
        if (remapped == (void *)-1) return NULL;

        struct large_meta *new_meta = (struct large_meta *)remapped;
        new_meta->map_size = page_aligned_size;
        new_meta->magic = LARGE_MAGIC;

        return (void *)((uintptr_t)remapped + LARGE_META_SIZE);
    }

    uintptr_t ptr_val = (uintptr_t)ptr;
    uintptr_t extent_base = ptr_val & ~(EXTENT_SIZE - 1);
    struct slab_meta *slab = (struct slab_meta *)extent_base;

    int old_bin_idx = get_bin_index(slab->size_class);
    int new_bin_idx = get_bin_index(size);

    if (old_bin_idx == new_bin_idx && old_bin_idx != -1) return ptr;

    void *new_ptr = bfmalloc(size);
    if (!new_ptr) return NULL;

    size_t old_size = size_classes[old_bin_idx];
    size_t copy_size = (size < old_size) ? size : old_size;

    internal_memcpy(new_ptr, ptr, copy_size);
    bffree(ptr);
    return new_ptr;
}

void bfmem_stats(void) {
    internal_print_string("\n========================================\n");
    internal_print_string("          BFMEM DIAGNOSTIC DUMP         \n");
    internal_print_string("========================================\n");
    
    size_t total_system_mapped = 0;
    
    for (int i = 0; i < ARENA_COUNT; i++) {
        total_system_mapped += arenas[i].total_mapped;
        if (arenas[i].total_mapped > 0) {
            internal_print_string("Arena [");
            internal_print_num(i);
            internal_print_string("]: Total Mapped Heap = ");
            internal_print_num(arenas[i].total_mapped);
            internal_print_string(" Bytes\n");
            
            for (int j = 0; j < BIN_COUNT; j++) {
                struct slab_meta *slab = arenas[i].slabs[j];
                int active_slabs = 0;
                while (slab) {
                    active_slabs++;
                    slab = slab->next;
                }
                if (active_slabs > 0) {
                    internal_print_string("  -> Bin Class [");
                    internal_print_num(size_classes[j]);
                    internal_print_string(" Bytes]: Active Slabs = ");
                    internal_print_num(active_slabs);
                    internal_print_string("\n");
                }
            }
        }
    }
    internal_print_string("----------------------------------------\n");
    internal_print_string("Aggregated Heap Allocation: ");
    internal_print_num(total_system_mapped);
    internal_print_string(" Bytes\n");
    internal_print_string("========================================\n\n");
}
