
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

// Stress the xv6 logging system by having several processes write
// concurrently to their own files.

#define N  50
#define SZ 2000

char buf[SZ];

int
main(int argc, char **argv)
{
  int fd, n;

  for (int i = 1; i < argc; i++) {
    int pid1 = fork();

    if (pid1 < 0) {
      printf("%s: fork failed\n", argv[0]);
      exit(1);
    }

    if (pid1 == 0) {
      fd = open(argv[i], O_CREATE | O_RDWR);
      if (fd < 0) {
        printf("%s: create %s failed\n", argv[0], argv[i]);
        exit(1);
      }

      printf("created %s\n", argv[i]);

      memset(buf, '0' + i, SZ);

      for (int j = 0; j < N; j++) {
        if ((n = write(fd, buf, SZ)) != SZ) {
          printf("write failed %d\n", n);
          exit(1);
        }
      }

      close(fd);
      exit(0);
    }
  }

  int xstatus;
  for (int i = 1; i < argc; i++) {
    wait(&xstatus);
    if (xstatus != 0)
      exit(xstatus);
  }

  return 0;
}
