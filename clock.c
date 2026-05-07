#include <stdio.h>
#include <time.h>

static struct timespec start;

struct timespec timespec_diff(struct timespec a, struct timespec b) {
    struct timespec diff;

    if ((a.tv_nsec - b.tv_nsec) < 0) {
        diff.tv_sec  = a.tv_sec - b.tv_sec - 1;
        diff.tv_nsec = a.tv_nsec - b.tv_nsec + 1000000000L;
    } else {
        diff.tv_sec  = a.tv_sec - b.tv_sec;
        diff.tv_nsec = a.tv_nsec - b.tv_nsec;
    }

    return diff;
}

void reset_clock(void) {
    int e = clock_gettime(CLOCK_MONOTONIC, &start);
    if (e < 0) {
        perror("clock_gettime");
        start.tv_sec = 0;
        start.tv_nsec = 0;
    }
}

long long milliseconds_since_reset(void) {
    struct timespec ts;
    int e = clock_gettime(CLOCK_MONOTONIC, &ts);
    if (e < 0) return 0;
    struct timespec diff = timespec_diff(ts, start);
    long long millis = diff.tv_sec * 1000 + diff.tv_nsec / 1000000L;
    return millis;
}
