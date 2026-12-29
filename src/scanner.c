#include "scanner.h"
#include "banner.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#define MAX_PENDING 100

int scan_ports(const char *ip, int start_port, int end_port) {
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

        if (port == 22) {
          grab_ssh_banner(fd);
        } else if (port == 80 || port == 8080) {
          // Try HTTP banner grabbing on this connected socket.
          grab_http_banner(fd);
        }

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
        if (errno == EINTR) {
          continue;
        }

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

          if (ports[i] == 22) {
            grab_ssh_banner(fds[i].fd);
          } else if (ports[i] == 80 || ports[i] == 8080) {
            // Try HTTP banner grabbing on this connected socket.
            grab_http_banner(fds[i].fd);
          }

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
