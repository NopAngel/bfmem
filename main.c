#include <stdio.h>
#include <stdint.h>
#include <pthread.h>

extern void* bfmalloc(size_t size);
extern void* bfrealloc(void *ptr, size_t size);
extern void bffree(void *ptr);
extern void bfmem_stats(void);

void* dynamic_thread_worker(void* arg) {
    uintptr_t id = (uintptr_t)arg;
    
    /* Mix profile allocation sizes to populate different bins */
    void* p1 = bfmalloc(16);
    void* p2 = bfmalloc(64);
    
    bffree(p1);
    bffree(p2);
    return NULL;
}

int main(void) {
    printf("--- Launching Ultimate BFMEM Enterprise Framework ---\n");

    printf("[1] Creating massively concurrent isolated thread clusters...\n");
    pthread_t thread_pool[4];
    for (uintptr_t i = 0; i < 4; i++) {
        pthread_create(&thread_pool[i], NULL, dynamic_thread_worker, (void*)i);
    }
    for (int i = 0; i < 4; i++) {
        pthread_join(thread_pool[i], NULL);
    }

    printf("[2] Testing Large-Scale Zero-Copy mremap execution:\n");
    void *large_chunk = bfmalloc(200 * 1024); /* 200 KB mapped via sys_mmap */
    printf("Original large chunk address: %p\n", large_chunk);
    
    large_chunk = bfrealloc(large_chunk, 400 * 1024); /* Expand to 400 KB via sys_mremap */
    printf("Expanded large chunk address: %p\n", large_chunk);
    bffree(large_chunk);

    printf("[3] Triggering Core Introspection Dump:");
    bfmem_stats();

    printf("--- Ultimate BFMEM Suite Completed Successfully! ---\n");
    return 0;
}
