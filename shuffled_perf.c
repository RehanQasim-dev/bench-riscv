#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h> // For sysconf
static inline uint64_t read_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}

void shuffle_indices(size_t* array, size_t n) {
    for (size_t i = 0; i < n - 1; i++) {
        array[i] = i + 1;
    }
    array[n - 1] = 0;

    for (size_t i = n - 1; i > 0; i--) {
        size_t j = rand() % (i + 1); 
        size_t temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}


double measure_latency(size_t buffer_size_bytes) {
    size_t num_elements = buffer_size_bytes / sizeof(size_t);
    size_t* chase_array = (size_t*)malloc(buffer_size_bytes);
    if (!chase_array) {
        perror("malloc failed");
        return -1.0;
    }

    shuffle_indices(chase_array, num_elements);
    
    const size_t access_count = 10000000;
    
    volatile size_t idx = 0;
    for (size_t i = 0; i < num_elements; i++) {
        idx = chase_array[idx];
    }

    uint64_t min_time = UINT64_MAX;
    uint64_t max_time = 0;
    uint64_t total_time = 0;
    char filename[64];
    snprintf(filename, sizeof(filename), "buffer_%zu.txt", buffer_size_bytes);
    FILE* f = fopen(filename, "w");
    uint64_t t1 = read_time_ns();
    idx = 0; // Reset index
    for (size_t i = 0; i < access_count; i++) {
        idx = chase_array[idx];
    }
    uint64_t t2 = read_time_ns();

    if (idx == 12345) printf("impossible\n");

    free(chase_array);

    return (double)(t2 - t1) / access_count;
}


int main() {
    srand(time(NULL));

    long l1_size = sysconf(_SC_LEVEL1_DCACHE_SIZE);
    long l2_size = sysconf(_SC_LEVEL2_CACHE_SIZE);
    
    printf("Detected Cache Sizes:\n");
    printf("  L1 Data Cache: %ld KB\n", l1_size / 1024);
    printf("  L2 Cache:      %ld KB\n\n", l2_size / 1024);

    // --- Define buffer sizes for each test ---
    size_t l1_test_size = l1_size / 2;      // Guaranteed to fit in L1
    size_t l2_test_size = l2_size / 2;      // Larger than L1, but fits in L2
    size_t dram_test_size = l2_size * 10;   // Much larger than L2

    printf("Running tests...\n");
    printf("Buffer sizes:\n");
    printf("  L1 Hit test:   %zu KB\n", l1_test_size / 1024);
    printf("  L2 Hit test:   %zu KB\n", l2_test_size / 1024);
    printf("  DRAM miss test: %zu KB\n\n", dram_test_size / 1024);

    double l1_ns = measure_latency(l1_test_size);
    double l2_ns = measure_latency(l2_test_size);
    double dram_ns = measure_latency(dram_test_size);

    printf("==========================================\n");
    printf("        Memory Latency Results\n");
    printf("==========================================\n");
    printf("L1 Cache Hit:  ~%.2f ns\n", l1_ns);
    printf("L2 Cache Hit:  ~%.2f ns\n", l2_ns);
    printf("DRAM Access:   ~%.2f ns\n", dram_ns);
    printf("==========================================\n");

    return 0;
}