#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "common.h"

int main(int argc, char *argv[]) {
    int cpu_id = (argc > 1) ? atoi(argv[1]) : 0;
    int jobs = (argc > 2) ? atoi(argv[2]) : 2;

    CpuLoadStats stat;
    stat.cpu_id = cpu_id;
    stat.active_jobs = jobs;
    stat.utilization = (jobs > 8) ? 100.0 : (jobs * 12.5);

    fwrite(&stat, sizeof(CpuLoadStats), 1, stdout);
    fflush(stdout);
    usleep(200000);
    return 0;
}
