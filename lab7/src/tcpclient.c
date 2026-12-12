
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
  int fd;
  ssize_t nread;
  struct sockaddr_in servaddr;

  if (argc != 4) {
    printf("Usage: %s <IP> <port> <bufsize>\n", argv[0]);
    exit(1);
  }

  char *port_end, *buf_end;
  long port = strtol(argv[2], &port_end, 10);
  long bufsize = strtol(argv[3], &buf_end, 10);

  if (*port_end != '\0' || port < 1 || port > 65535 ||
      *buf_end != '\0' || bufsize < 1 || bufsize > 65507) {
    printf("Invalid port or buffer size\n");
    exit(1);
  }

  char buf[bufsize];

  if ((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
    perror("socket creating");
    exit(1);
  }

  memset(&servaddr, 0, sizeof(servaddr));
  servaddr.sin_family = AF_INET;

  if (inet_pton(AF_INET, argv[1], &servaddr.sin_addr) <= 0) {
    fprintf(stderr, "Invalid IP address\n");
    exit(1);
  }

  servaddr.sin_port = htons(port);

  if (connect(fd, (struct sockaddr *)&servaddr,
              sizeof(servaddr)) < 0) {
    perror("connect");
    exit(1);
  }

  if (write(1, "Input message to send\n", 22) < 0) {
    perror("write");
    exit(1);
  }

  while ((nread = read(0, buf, bufsize)) > 0) {
    if (write(fd, buf, nread) < 0) {
      perror("write");
      exit(1);
    }
  }

  if (nread < 0) {
    perror("read");
    exit(1);
  }

  close(fd);
  exit(0);
}
