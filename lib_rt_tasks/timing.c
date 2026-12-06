#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "rt_tasks.h"

#define TIMING_MARGIN 10

// Allocate one record per activation (+ margin) BEFORE the threads start.
// memset touches every page, so with mlockall they are already in RAM
// and the real-time loop never has a page fault when it writes here.
int timing_init(struct timing_log *timing, const char *task_name, int64_t period_ns){
    timing->task_name = task_name;
    timing->size = (int)(DURATION_NS / period_ns) + TIMING_MARGIN;
    timing->count = 0;
    timing->rec = malloc(sizeof(struct timing_record) * timing->size);
    if(timing->rec == NULL){
        return -1;
    }
    memset(timing->rec, 0, sizeof(struct timing_record) * timing->size);
    return 0;
}

// Read both clocks at the start of an activation.
// Returns 0 on success, -1 on error (errno is set by clock_gettime).
int timing_start(struct timespec *start_mono, struct timespec *start_cpu){
    if(clock_gettime(CLOCK_MONOTONIC, start_mono) == -1){
        return -1;
    }
    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID, start_cpu) == -1){
        return -1;
    }
    return 0;
}

// Read both clocks at the end of an activation and store one record.
// release_ns is the time the activation should have started (t0 + k*T).
int timing_stop(struct timing_log *timing, int64_t release_ns,
                const struct timespec *start_mono, const struct timespec *start_cpu){
    struct timespec end_cpu;
    struct timespec end_mono;

    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &end_cpu) == -1){
        return -1;
    }
    if(clock_gettime(CLOCK_MONOTONIC, &end_mono) == -1){
        return -1;
    }
    if(timing->count >= timing->size){ // never write after the end of the array
        return 0;
    }
    timing->rec[timing->count].latency_ns = timespec_to_ns(*start_mono) - release_ns;
    timing->rec[timing->count].comp_ns = timespec_to_ns(end_cpu) - timespec_to_ns(*start_cpu);
    timing->rec[timing->count].resp_ns = timespec_to_ns(end_mono) - release_ns;
    timing->count++;
    return 0;
}

// Write <file_name>_timing_<task>.dat: k latency_us comp_us resp_us
int timing_save(const struct timing_log *timing, const char *file_name){
    char name[128];
    int len_name;
    len_name = snprintf(name, sizeof(name), "%s_timing_%s.dat", file_name, timing->task_name);
    if((len_name < 0) || (len_name >= (int)sizeof(name))){
        fprintf(stderr, "timing_save: The file name is too long\n");
        return -1;
    }
    FILE *timing_file = fopen(name, "w");
    if(timing_file == NULL){
        perror("timing_save: fopen");
        return -1;
    }
    for(int k = 0; k < timing->count; k++){
        fprintf(timing_file, "%d\t%.3f\t%.3f\t%.3f\n", k,
                timing->rec[k].latency_ns / 1000.0,
                timing->rec[k].comp_ns / 1000.0,
                timing->rec[k].resp_ns / 1000.0);
    }
    if(fclose(timing_file) == EOF){
        perror("timing_save: fclose");
        return -1;
    }
    return 0;
}

void timing_free(struct timing_log *timing){
    free(timing->rec);
    timing->rec = NULL;
}
