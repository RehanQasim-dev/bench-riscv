#ifndef PERF_COUNTERS_H
#define PERF_COUNTERS_H
#include <stdint.h> 
typedef enum {
    COUNT_ALL,        
    COUNT_USER_ONLY  
} CounterMode;

int start_performance_counters(CounterMode mode);

void stop_performance_counters(int handle);
void pin_to_core(int core_num);
void boost_priority(void);
inline uint64_t read_rdcycle(void);
inline uint64_t read_rdcycle(void) {
    uint64_t cycles;
    asm volatile ("rdcycle %0" : "=r"(cycles));
    return cycles;
}
#endif
