#ifndef BUFFER_H
#define BUFFER_H
#include <stdint.h>

// Arrival rate: (b) 100 records/s + (i) 20 records/s = 120 records/s.
// 120 records/s * 20 s = 2400 records. With 2500 slots the whole run fits,
// so a real-time task never waits for a free slot, even if the logger
// does not run at all (for example, with one core and hackbench).
#define BUFFER_SIZE 2500

struct log_record {
    int64_t time_us;
    double u[2];
    double y[3];
    char process_name;
};

typedef struct{
    int in;
    int out;
    struct log_record buf[BUFFER_SIZE];
} Buffer;

extern void buffer_init(Buffer *b);
extern int buffer_count(const Buffer *b);
extern int buffer_append(struct log_record *item, Buffer *b);
extern int buffer_take(struct log_record *item, Buffer *b);

#endif
