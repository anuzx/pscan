#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define MAX_PENDING 100

void grab_http_banner(int fd) {
  const char *request = "HEAD / HTTP/1.0\r\n"
                        "Host: localhost\r\n"
                        "Connection: close\r\n"
                        "\r\n";

  size_t request_len = strlen(request);
  size_t sent = 0;

  // Send the complete HTTP request.
  while (sent < request_len) {
    struct pollfd pfd = {.fd = fd, .events = POLLOUT};

    int ready = poll(&pfd, 1, 2000);

    if (ready <= 0) {
      printf("HTTP request timed out or poll failed\n");
      return;
    }

    ssize_t n = send(fd, request + sent, request_len - sent, 0);

    if (n > 0) {
      sent += (size_t)n;
    } else if (n == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
      continue;
    } else {
      perror("send");
      return;
    }
  }

  // Wait for the HTTP response.
  char response[4096];
  size_t received = 0;

  while (received < sizeof(response) - 1) {
    struct pollfd pfd = {.fd = fd, .events = POLLIN};

    int ready = poll(&pfd, 1, 2000);

    if (ready == 0) {
      printf("HTTP response timed out\n");
      break;
    }

    if (ready == -1) {
      if (errno == EINTR) {
        continue;
      }

      perror("poll");
      break;
    }

    ssize_t n =
        recv(fd, response + received, sizeof(response) - 1 - received, 0);

    if (n > 0) {
      received += (size_t)n;
      response[received] = '\0';

      // Stop once we have received the HTTP headers.
      if (strstr(response, "\r\n\r\n") != NULL) {
        break;
      }
    } else if (n == 0) {
      break;
    } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
      continue;
    } else {
      perror("recv");
      break;
    }
  }

  if (received > 0) {
    response[received] = '\0';

    printf("HTTP response:\n%s\n", response);
  }
}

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

  // describe the server address
  struct sockaddr_in server = {0};

  server.sin_family = AF_INET;

  if (inet_pton(AF_INET, ip, &server.sin_addr) != 1) {
    fprintf(stderr, "Invalid IPv4 address\n");
    return 1;
  }

  // Scan ports in batches of at most MAX_PENDING.
  for (int batch_start = start_port; batch_start <= end_port;
       batch_start += MAX_PENDING) {

    struct pollfd fds[MAX_PENDING];
    int ports[MAX_PENDING];
    nfds_t pending = 0;

    int batch_end = batch_start + MAX_PENDING - 1;

    if (batch_end > end_port) {
      batch_end = end_port;
    }

    // Start non-blocking connection attempts.
    for (int port = batch_start; port <= batch_end; port++) {

      int fd = socket(AF_INET, SOCK_STREAM, 0);

      if (fd == -1) {
        perror("socket");
        return 1;
      }

      int flags = fcntl(fd, F_GETFL, 0);

      if (flags == -1 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        perror("fcntl");
        close(fd);
        return 1;
      }

      server.sin_port = htons((uint16_t)port);

      int result = connect(fd, (struct sockaddr *)&server, sizeof(server));

      if (result == 0) {
        printf("Port %d: OPEN\n", port);
        close(fd);
      } else if (errno == EINPROGRESS) {

        // Save this socket for poll().
        fds[pending].fd = fd;
        fds[pending].events = POLLOUT;
        fds[pending].revents = 0;

        ports[pending] = port;
        pending++;
      } else {
        int err = errno;

        if (err == ECONNREFUSED) {
          printf("Port %d: CLOSED\n", port);
        } else {
          printf("Port %d: ERROR (%d)\n", port, err);
        }

        close(fd);
      }
    }

    // Monitor all pending connections.
    while (pending > 0) {

      int ready = poll(fds, pending, 5000);

      if (ready == -1) {
        perror("poll");

        for (nfds_t i = 0; i < pending; i++) {
          close(fds[i].fd);
        }

        return 1;
      }

      if (ready == 0) {
        // No socket became ready within 5 seconds.
        for (nfds_t i = 0; i < pending; i++) {
          printf("Port %d: TIMEOUT\n", ports[i]);
          close(fds[i].fd);
        }

        pending = 0;
        break;
      }

      for (nfds_t i = 0; i < pending;) {

        if (fds[i].revents == 0) {
          i++;
          continue;
        }

        // Check the actual connection result.
        int socket_error = 0;
        socklen_t error_length = sizeof(socket_error);

        if (getsockopt(fds[i].fd, SOL_SOCKET, SO_ERROR, &socket_error,
                       &error_length) == -1) {

          perror("getsockopt");

        } else if (socket_error == 0) {
          printf("Port %d: OPEN\n", ports[i]);
          // Try HTTP banner grabbing on this connected socket.
          grab_http_banner(fds[i].fd);

        } else if (socket_error == ECONNREFUSED) {
          printf("Port %d: CLOSED\n", ports[i]);

        } else if (socket_error == ETIMEDOUT) {
          printf("Port %d: TIMEOUT\n", ports[i]);

        } else {
          printf("Port %d: ERROR (%d)\n", ports[i], socket_error);
        }

        close(fds[i].fd);

        // Remove this completed socket from the pending array.
        fds[i] = fds[pending - 1];
        ports[i] = ports[pending - 1];
        pending--;
      }
    }
  }
  return 0;
}
