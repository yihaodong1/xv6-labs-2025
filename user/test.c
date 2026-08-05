// use to test null pointer dereference
#include "kernel/types.h"
#include "user/user.h"
#include "kernel/fcntl.h"
int
main(void)
{
  volatile int *p = 0;
  printf("%d\n", *p);
  printf("null pointer did not fault\n");
  exit(1);
}
