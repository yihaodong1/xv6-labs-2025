#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

const char splitter[] = " \r\t\n./,-";

int
is_delim(char c)
{
  for(int j = 0; splitter[j]; j++)
    if(c == splitter[j])
      return 1;
  return 0;
}

int
main(int argc, char *argv[])
{
  if(argc < 2){
    fprintf(2, "Usage: sixfive <file>\n");
    exit(1);
  }
  else{
    for(int i = 1; i < argc; i++){
      int fd = open(argv[i], 0);
      if(fd < 0){
        fprintf(2, "sixfive: cannot open %s\n", argv[i]);
        exit(1);
      }
      char buf[512];
      int n;
      while((n = read(fd, buf, sizeof(buf))) > 0){
        int i = 0;
        while(i < n){
          // scan for the next delimiter
          int k = i;
          while(k < n && !is_delim(buf[k]))
            k++;

          if(k < n){
            // found a delimiter; null-terminate and parse the token
            buf[k] = 0;
            int num = atoi(buf + i);
            if(num && (num % 5 == 0 || num % 6 == 0))
              printf("%d\n", num);
            i = k + 1;
          } else if(n < sizeof(buf)){
            // no delimiter, but this is the last read; process the remainder
            buf[n] = 0;
            int num = atoi(buf + i);
            if(num && (num % 5 == 0 || num % 6 == 0))
              printf("%d\n", num);
            break;
          } else {
            // buffer full, no delimiter: a token spans across buffer boundary.
            // move the partial token to the front and read more data.
            n = n - i;
            memmove(buf, buf + i, n);
            int nn = read(fd, buf + n, sizeof(buf) - n);
            if(nn <= 0){
              buf[n] = 0;
              int num = atoi(buf);
              if(num && (num % 5 == 0 || num % 6 == 0))
                printf("%d\n", num);
              goto done;
            }
            n += nn;
            i = 0;
          }
        }
      }
    done:
      close(fd);
    }
  }
  
  exit(0);
}
