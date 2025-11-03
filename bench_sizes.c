#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <limits.h> // For UINT64_MAX

#define CACHE_LINE_SIZE 64
#define ELEMENT_SIZE sizeof(void*)
#define ELEMS_PER_LINE (CACHE_LINE_SIZE / ELEMENT_SIZE)
#define TOTAL_RUNS 10
static inline uint64_t read_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}


void create_chase_array(void **buffer, size_t buffer_size_bytes) {
    size_t num_lines = buffer_size_bytes / CACHE_LINE_SIZE;

    size_t *line_indices = malloc(num_lines * sizeof(size_t));
    for (size_t i = 0; i < num_lines; i++)
        line_indices[i] = i;
    for (size_t i = num_lines - 1; i > 0; i--) {
        size_t j = rand() % (i + 1);
        size_t tmp = line_indices[i];
        line_indices[i] = line_indices[j];
        line_indices[j] = tmp;
    }

    for (size_t elem_idx = 0; elem_idx < ELEMS_PER_LINE; elem_idx++) {
        for (size_t i = 0; i < num_lines - 1; i++) {
            size_t cur_line = line_indices[i];
            size_t next_line = line_indices[i + 1];

            void **cur_ptr = (void **)((char *)buffer +
                                       cur_line * CACHE_LINE_SIZE +
                                       elem_idx * ELEMENT_SIZE);
            void *next_addr = (void *)((char *)buffer +
                                       next_line * CACHE_LINE_SIZE +
                                       elem_idx * ELEMENT_SIZE);
            *cur_ptr = next_addr;
        }

        size_t last_line = line_indices[num_lines - 1];
        size_t next_elem = (elem_idx + 1) % ELEMS_PER_LINE;
        size_t first_line = line_indices[0];

        void **last_ptr = (void **)((char *)buffer +
                                    last_line * CACHE_LINE_SIZE +
                                    elem_idx * ELEMENT_SIZE);
        void *next_addr = (void *)((char *)buffer +
                                   first_line * CACHE_LINE_SIZE +
                                   next_elem * ELEMENT_SIZE);
        *last_ptr = next_addr;
    }

    free(line_indices);
}

void measure_latency(size_t buffer_size_bytes, double* avg_ns, uint64_t* min_ns, uint64_t* max_ns) {
    void* chase_buffer;
    if (posix_memalign(&chase_buffer, CACHE_LINE_SIZE, buffer_size_bytes) != 0) {
        perror("posix_memalign failed");
        exit(1);
    }

    create_chase_array((void**)chase_buffer, buffer_size_bytes);
    
    const size_t num_elements = buffer_size_bytes / ELEMENT_SIZE;
    
    volatile void** p = (volatile void**)chase_buffer;

    for (size_t warumup_runs = 0; warumup_runs < 2; warumup_runs++) {
    for (size_t i = 0; i < num_elements; i++) {
        p = (volatile void**)*p;
    }
}
    uint64_t min_lat = UINT64_MAX;
    uint64_t max_lat = 0;
    uint64_t sum_lat = 0;
    
    p = (volatile void**)chase_buffer; 

    for (size_t runs=0; runs<TOTAL_RUNS; runs++){
    for (size_t i = 0; i < num_elements; i++) {
        uint64_t t1 = read_time_ns();
        p = (volatile void**)*p; 
        uint64_t t2 = read_time_ns();
        
        uint64_t latency = t2 - t1;
        
        sum_lat += latency;
        if (latency < min_lat) min_lat = latency;
        if (latency > max_lat) max_lat = latency;
    }
}

    if (p == (void**)0x12345) printf("This will never be printed.\n");

    free(chase_buffer);

    *avg_ns = (double)sum_lat / (num_elements * TOTAL_RUNS);
    *min_ns = min_lat;
    *max_ns = max_lat;
}

int main() {
    srand(time(NULL));
    const size_t start_size_kb = 8;
    const size_t end_size_kb = 5120;
    const size_t step_size_kb = 8;
    const char* output_filename = "latency_data.csv";

    FILE* fp = fopen(output_filename, "w");
    if (fp == NULL) {
        perror("Failed to open output file");
        return 1;
    }

    fprintf(fp, "Size_KB,Avg_Latency_ns\n");

    printf("Starting memory latency benchmark...\n");
    printf("Buffer sizes from %zu KB to %zu KB, with a step of %zu KB.\n",
           start_size_kb, end_size_kb, step_size_kb);
    printf("Results will be saved to %s\n\n", output_filename);
    printf("This may take a few minutes...\n");

    // Loop through all the specified buffer sizes
    for (size_t current_size_kb = start_size_kb; current_size_kb <= end_size_kb; current_size_kb += step_size_kb) {
        size_t buffer_size_bytes = current_size_kb * 1024;

        double avg_ns;
        uint64_t min_ns, max_ns; 
        printf("Testing size: %4zu KB\r", current_size_kb);
        fflush(stdout);

        measure_latency(buffer_size_bytes, &avg_ns, &min_ns, &max_ns);

        fprintf(fp, "%zu,%.4f\n", current_size_kb, avg_ns);
    }

    fclose(fp);

    printf("\n\nBenchmark finished.\n");
    printf("Data successfully written to %s\n", output_filename);
    printf("You can now use the provided Python script to plot the results.\n");

    return 0;
}
