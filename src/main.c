#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <poll.h>
// ./pscan <ip> <starting_port> <ending_port>
// argv[0] -> program name
// argv[1] -> target ip
// argv[2] -> starting port
// argv[3] -> ending port
int main(int argc, char *argv[]) {
  // arg : tells how many arguments were passed
  // argv : contains the arguments as strings

  if (argc != 4) {
    fprintf(stderr, "Usage: ./pscan <IP> <START_PORT> <END_PORT>\n");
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

  // describe the server address
  struct sockaddr_in server = {0};

  server.sin_family = AF_INET;

  if (inet_pton(AF_INET, ip, &server.sin_addr) != 1) {
    fprintf(stderr, "Invalid IPv4 address\n");
    return 1;
  }

  // scan ports
  for (int port = start_port; port <= end_port; port++) {

    // create TCP socket
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    if (fd == -1) {
      perror("socket");
      return 1;
    }

    // Get the current socket flags
    int flags = fcntl(fd, F_GETFL, 0);

    if (flags == -1) {
      perror("fcntl F_GETFL");
      close(fd);
      return 1;
    }

    // Enable non-blocking mode
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
      perror("fcntl F_SETFL");
      close(fd);
      return 1;
    }

    server.sin_port = htons((uint16_t)port);

    // Establish the TCP connection
    int result = connect(fd, (struct sockaddr *)&server, sizeof(server));

    if (result == 0) {
      printf("Port %d: OPEN\n", port);
    } else {
      // Save errno immediately after connect() fails.
      int err = errno;

      if (err == EINPROGRESS) {
        printf("Port %d: CONNECTION PENDING\n", port);
      } else if (err == ECONNREFUSED) {
        printf("Port %d: CLOSED\n", port);
      } else {
        printf("Port %d: ERROR (%d)\n", port, err);
      }
    }

    // release the socket
    close(fd);
  }
  return 0;
}
