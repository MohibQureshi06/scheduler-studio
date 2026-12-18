#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int pid = getpid();
  setpriority(pid, 20);

  for(volatile int i = 0; i < 50000000; i++);

  struct proctimes pt;
  if(getproctimes(pid, &pt) == 0){
    printf("PID %d -> run_ticks: %d, wait_ticks: %d\n", pid, (int)pt.run_ticks, (int)pt.wait_ticks);
  }
  for(int c = 0; c < 3; c++){
    printf("CPU %d busy_ticks: %d\n", c, getcpuload(c));
  }
  exit(0);
}
