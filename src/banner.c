#include "banner.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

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

// grabbing ssh banner
void grab_ssh_banner(int fd) {
  char response[1024];
  size_t received = 0;

  // Wait for the SSH server to send its identification string.
  while (received < sizeof(response) - 1) {
    struct pollfd pfd = {.fd = fd, .events = POLLIN};

    int ready = poll(&pfd, 1, 2000);

    if (ready == 0) {
      printf("SSH banner timed out\n");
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

      // Stop once we have received the SSH identification line.
      if (strchr(response, '\n') != NULL) {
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

    printf("SSH banner: %s\n", response);
  }
}
