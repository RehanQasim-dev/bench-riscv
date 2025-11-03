#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h> // For sysconf

// The name of the output file
const char* OUTPUT_FILENAME = "latency_data_intel.txt";
const int CACHE_LINE_SIZE = 64;

static inline uint64_t read_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}


void shuffle_indices(size_t* chase_array, size_t num_elements) {
    const size_t ELEMENTS_PER_LINE = CACHE_LINE_SIZE / sizeof(size_t);
    const size_t num_cache_lines = num_elements / ELEMENTS_PER_LINE;

    // 1. Create and shuffle an array of cache line indices
    size_t* line_indices = (size_t*)malloc(num_cache_lines * sizeof(size_t));

    for (size_t i = 0; i < num_cache_lines; ++i) {
        line_indices[i] = i;
    }
    for (size_t i = num_cache_lines - 1; i > 0; i--) {
        size_t j = rand() % (i + 1);
        size_t temp = line_indices[i];
        line_indices[i] = line_indices[j];
        line_indices[j] = temp;
    }

    // 2. Build the pointer-chasing chain based on the shuffled line order
    for (size_t offset = 0; offset < ELEMENTS_PER_LINE; ++offset) {
        for (size_t i = 0; i < num_cache_lines; ++i) {
            size_t current_line_idx = line_indices[i];
            size_t current_element_idx = current_line_idx * ELEMENTS_PER_LINE + offset;

            size_t next_line_idx;
            size_t next_offset;

            if (i < num_cache_lines - 1) {
                next_line_idx = line_indices[i + 1];
                next_offset = offset;
            } else { 
                // Link to the first line of the *next* offset's chain
                next_line_idx = line_indices[0];
                // Wrap around to the first offset if we are at the last one
                next_offset = (offset + 1) % ELEMENTS_PER_LINE;
            }
            
            size_t next_element_idx = next_line_idx * ELEMENTS_PER_LINE + next_offset;
            chase_array[current_element_idx] = next_element_idx;
        }
    }
    free(line_indices);
}


double measure_latency(size_t buffer_size_bytes) {
    if (buffer_size_bytes < CACHE_LINE_SIZE) return -1.0;
    
    size_t* chase_array = (size_t*)aligned_alloc(CACHE_LINE_SIZE, buffer_size_bytes);
    if (!chase_array) {
        perror("aligned_alloc failed");
        return -1.0;
    }
    size_t num_elements = buffer_size_bytes / sizeof(size_t);

    shuffle_indices(chase_array, num_elements);
    
    const size_t access_count = 5 * num_elements;
    
    volatile size_t idx = 0;
    for (size_t i = 0; i < num_elements; i++) {
        idx = chase_array[idx];
    }

    uint64_t t1 = read_time_ns();
    idx = 0;
    for (size_t i = 0; i < access_count; i++) {
        idx = chase_array[idx];
    }
    uint64_t t2 = read_time_ns();

    if (idx == 12345) printf("impossible\n"); // Prevent optimization

    free(chase_array);

    return (double)(t2 - t1) / access_count;
}

int main() {
    srand(time(NULL));

    FILE *outfile = fopen(OUTPUT_FILENAME, "w");
    if (outfile == NULL) {
        perror("Error opening output file");
        return 1;
    }
    
    printf("Starting memory latency benchmark with cache-aware access pattern...\n");
    printf("Results will be saved to %s\n", OUTPUT_FILENAME);

    const int NUM_TRIALS = 10;
    printf("Each buffer size will be tested %d times.\n", NUM_TRIALS);
    
    const size_t start_kb = 8;
    const size_t end_kb = 5120;
    const size_t step_kb = 8;

    size_t total_steps = (end_kb - start_kb) / step_kb + 1;
    size_t current_step = 0;

    for (size_t current_kb = start_kb; current_kb <= end_kb; current_kb += step_kb) {
        current_step++;
        
        // Update progress bar
        float progress = (float)current_step / total_steps;
        int bar_width = 50;
        int pos = bar_width * progress;

        printf("\r[");
        for (int i = 0; i < bar_width; ++i) {
            if (i < pos) printf("=");
            else if (i == pos) printf(">");
            else printf(" ");
        }
        printf("] %.1f%% (Testing: %zu KB)  ", progress * 100.0, current_kb);
        fflush(stdout);
        
        double total_latency_for_trials = 0.0;
        size_t buffer_size_bytes = current_kb * 1024;
        
        for (int trial = 0; trial < NUM_TRIALS; ++trial) {
            total_latency_for_trials += measure_latency(buffer_size_bytes);
        }

        double final_avg_latency = total_latency_for_trials / NUM_TRIALS;

        if (final_avg_latency >= 0) {
            fprintf(outfile, "%zu %.4f\n", current_kb, final_avg_latency);
        }
    }

    fclose(outfile);
    
    printf("\n\nBenchmark finished. Data saved to %s.\n", OUTPUT_FILENAME);

    return 0;
}