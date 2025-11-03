#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h> // For sysconf

const char* OUTPUT_FILENAME = "latency_data.txt";
const int NUM_TRIALS =20;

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

    shuffle_indices(chase_array, num_elements);
    
    
    volatile size_t idx = 0;
    for (size_t i = 0; i < num_elements; i++) {
        idx = chase_array[idx];
    }

    idx = 0;
    uint64_t t1 = read_time_ns();
    for (size_t i = 0; i < num_elements; i++) {
        idx = chase_array[idx];
    }
    uint64_t t2 = read_time_ns();

    if (idx == 12345) printf("impossible\n");

    free(chase_array);

    return (double)(t2 - t1) / num_elements;
}

int main() {
    srand(time(NULL));

    FILE *outfile = fopen(OUTPUT_FILENAME, "w");
    if (outfile == NULL) {
        perror("Error opening output file");
        return 1;
    }
    
    printf("Starting memory latency benchmark...\n");
    printf("Results will be saved to %s\n", OUTPUT_FILENAME);
    
    const size_t start_kb = 8;
    const size_t end_kb = 5120;
    const size_t step_kb = 8;

    for (size_t current_kb = start_kb; current_kb <= end_kb; current_kb += step_kb) {
        
        printf("Testing size: %5zu KB\r", current_kb);
        fflush(stdout); 

        double total_latency_for_trials = 0.0;
        size_t buffer_size_bytes = current_kb * 1024;

        for (int trial = 0; trial < NUM_TRIALS; ++trial) {
            total_latency_for_trials += measure_latency(buffer_size_bytes);
        }

        double final_avg_latency = total_latency_for_trials / NUM_TRIALS;

        fprintf(outfile, "%zu %.4f\n", current_kb, final_avg_latency);
    }

    fclose(outfile);
    
    printf("\nBenchmark finished. Data saved to %s.\n", OUTPUT_FILENAME);

    return 0;
}