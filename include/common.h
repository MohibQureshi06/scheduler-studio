#ifndef COMMON_H
#define COMMON_H

#define FIFO_M1_M2 "/tmp/sched_m1_m2"
#define FIFO_M2_M3 "/tmp/sched_m2_m3"
#define FIFO_M3_M1 "/tmp/sched_m3_m1"

typedef struct {
    int pid;
    int arrival_time;
    int burst_time;
    int remaining_time;
    int priority;
    int wait_time;
} ProcessInfo;



typedef struct {
    int cpu_id;
    int active_jobs;
    double utilization;
} CpuLoadStats;

#endif
