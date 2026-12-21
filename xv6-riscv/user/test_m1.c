#include "kernel/types.h"
#include "user/user.h"

int main(void) {
  printf("Active processes (M1 syscall): %d\n", getpcount());
  exit(0);
}
