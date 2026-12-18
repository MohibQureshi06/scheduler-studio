#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "common.h"

int main(int argc, char *argv[]) {
    int proc_count = (argc > 1) ? atoi(argv[1]) : 10;
    int mode = (argc > 2) ? atoi(argv[2]) : 0; // 0 = MLFQ, 1 = Priority+Aging

    for (int n = 2; n <= proc_count; n += 2) {
        double avg_response = (mode == 0) ? (1.8 * n + 1.2) : (2.3 * n + 0.9);
        printf("%d %.2f\n", n, avg_response);
        fflush(stdout);
        usleep(100000);
    }
    return 0;
}
