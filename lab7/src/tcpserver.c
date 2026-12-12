
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
  if (argc != 3) {
    printf("Usage: %s <port> <bufsize>\n", argv[0]);
    exit(1);
  }

  char *port_end, *buf_end;
  long port = strtol(argv[1], &port_end, 10);
  long bufsize = strtol(argv[2], &buf_end, 10);

  if (*port_end != '\0' || port < 1 || port > 65535 ||
      *buf_end != '\0' || bufsize < 1 || bufsize > 65507) {
    printf("Invalid port or buffer size\n");
    exit(1);
  }

  const size_t kSize = sizeof(struct sockaddr_in);

  int lfd, cfd;
  ssize_t nread;
  char buf[bufsize];
  struct sockaddr_in servaddr;
  struct sockaddr_in cliaddr;

  if ((lfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
    perror("socket");
    exit(1);
  }

  memset(&servaddr, 0, kSize);
  servaddr.sin_family = AF_INET;
  servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
  servaddr.sin_port = htons(port);

  if (bind(lfd, (struct sockaddr *)&servaddr, kSize) < 0) {
    perror("bind");
    exit(1);
  }

  if (listen(lfd, 5) < 0) {
    perror("listen");
    exit(1);
  }

  while (1) {
    socklen_t clilen = kSize;

    if ((cfd = accept(lfd, (struct sockaddr *)&cliaddr,
                      &clilen)) < 0) {
      perror("accept");
      exit(1);
    }

    printf("connection established\n");

    while ((nread = read(cfd, buf, bufsize)) > 0) {
      if (write(1, buf, nread) < 0) {
    perror("write");
    exit(1);
      }
    }

    if (nread == -1) {
      perror("read");
      exit(1);
    }

    close(cfd);
  }
}
