#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

// ./pscan <ip> <starting_port> <ending_port>
// argv[0] -> program name
// argv[1] -> target ip
// argv[2] -> starting port
// argv[3] -> ending port
int main(int argc, char *argv[]) {
  // arg : tells how many arguments were passed
  // argv : contains the arguments as strings

  if (argc != 4) {
    printf("Usage: ./pscan <IP> <START_PORT> <END_PORT>\n");
    return 1;
  }

  char *ip = argv[1];
  int start_port = atoi(argv[2]);
  int end_port = atoi(argv[3]);

  // describe the server address
  struct sockaddr_in server = {0};

  server.sin_family = AF_INET;

  if (inet_pton(AF_INET, ip, &server.sin_addr) != 1) {
    fprintf(stderr, "Invalid IPv4 address\n");
    return 1;
  }

  for (int port = start_port; port <= end_port; port++) {

    // create TCP socket
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    if (fd == -1) {
      perror("socket");
      return 1;
    }

    server.sin_port = htons(port);

    // Establish the TCP connection
    int result = connect(fd, (struct sockaddr *)&server, sizeof(server));

    if (result == 0) {
      printf("Port %d: OPEN\n", port);
    }

    // Release the socket.
    close(fd);
  }

  return 0;
}
