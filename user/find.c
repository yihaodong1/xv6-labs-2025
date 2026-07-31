#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"
#include "kernel/fcntl.h"

void find(char *path, char *name, int argc, char *argv[])
{
  char buf[512], *p;
  int path_fd;
  struct dirent de;
  struct stat st;

  path_fd = open(path, O_RDONLY);
  while(read(path_fd, &de, sizeof(de)) == sizeof(de)){
    if(de.inum == 0)
      continue;
    if(strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0)
      continue;
    strcpy(buf, path);
    p = buf + strlen(buf);
    *p++ = '/';
    memmove(p, de.name, strlen(de.name));
    p[strlen(de.name)] = 0;
    if(stat(buf, &st) < 0){
      fprintf(2, "find: cannot stat %s\n", buf);
      continue;
    }
    switch(st.type){
      case T_FILE:
        if(strcmp(de.name, name) == 0){
          if(argc > 0 && strcmp(argv[0], "-exec") == 0){
            if(argc < 2){
              fprintf(2, "find: -exec requires a command\n");
              exit(1);
            }
            int pid = fork();
            if(pid == 0){
              char *exec_argv[argc + 1];
              exec_argv[0] = argv[1];
              for(int i = 1; i < argc - 1; i++){
                exec_argv[i] = argv[i + 1];
              }
              exec_argv[argc - 1] = buf;
              exec_argv[argc] = 0;
              exec(exec_argv[0], exec_argv);
              fprintf(2, "find: exec failed\n");
              exit(1);
            } else {
              wait(0);
            }
          } else {
            printf("%s\n", buf);
          }
        }
        break;
      case T_DIR:
        find(buf, name, argc, argv);
        break;
    }
  }
  close(path_fd);
}

int
main(int argc, char *argv[])
{

  if(argc < 3){
    fprintf(2, "Usage: find <path> <name>\n");
    exit(1);
  }
  char *path = argv[1];
  char *name = argv[2];
  argc -= 3;
  argv += 3;
  int fd;
  struct stat st;
  if((fd = open(path, O_RDONLY)) < 0){
    fprintf(2, "ls: cannot open %s\n", path);
    exit(1);
  }

  if(fstat(fd, &st) < 0){
    fprintf(2, "ls: cannot stat %s\n", path);
    close(fd);
    exit(1);
  }

  switch(st.type){
  case T_DEVICE:
  case T_FILE:
    close(fd);
    fprintf(2, "path should be a directory\n");
    break;
  case T_DIR:
    close(fd);
    find(path, name, argc, argv);
    break;
  }
  exit(0);
}
