#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "common.h"

int main(int argc, char *argv[]) {
    int count = (argc > 1) ? atoi(argv[1]) : 10;
    srand((unsigned int)(time(NULL) ^ getpid()));

    for (int i = 0; i < count; i++) {
        ProcessInfo p;
        p.pid = 1000 + i;
        p.arrival_time = i * 2;
        p.burst_time = (rand() % 8) + 2;
        p.remaining_time = p.burst_time;
        p.priority = (rand() % 5) + 1;
        p.wait_time = 0;

        fwrite(&p, sizeof(ProcessInfo), 1, stdout);
        fflush(stdout);
        usleep(150000);
    }
    return 0;
}
