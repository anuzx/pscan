#include "scanner.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

// argv[0] -> program name
// argv[1] -> target ip
// argv[2] -> starting port
// argv[3] -> ending port
int main(int argc, char *argv[]) {
  // arg : tells how many arguments were passed
  // argv : contains the arguments as strings

  if (argc != 4) {
    fprintf(stderr, "Usage: make run <IP> <START_PORT> <END_PORT>\n");
    return 1;
  }

  char *end;
  char *ip = argv[1];

  // Convert starting port
  errno = 0;
  long start = strtol(argv[2], &end, 10);

  if (errno == ERANGE || end == argv[2] || *end != '\0') {
    fprintf(stderr, "Invalid starting port\n");
    return 1;
  }

  // Convert ending port
  errno = 0;
  long finish = strtol(argv[3], &end, 10);

  if (errno == ERANGE || end == argv[3] || *end != '\0') {
    fprintf(stderr, "Invalid ending port\n");
    return 1;
  }

  // Validate port range
  if (start < 1 || start > 65535 || finish < 1 || finish > 65535 ||
      start > finish) {
    fprintf(stderr, "Port range must be between 1 and 65535, with START_PORT "
                    "<= END_PORT\n");
    return 1;
  }

  int start_port = (int)start;
  int end_port = (int)finish;

  return scan_ports(ip, start_port, end_port);
}
