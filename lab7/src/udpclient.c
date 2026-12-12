
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
  int sockfd;
  ssize_t n;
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

  char sendline[bufsize];
  char recvline[bufsize + 1];

  memset(&servaddr, 0, sizeof(servaddr));
  servaddr.sin_family = AF_INET;
  servaddr.sin_port = htons(port);

  if (inet_pton(AF_INET, argv[1], &servaddr.sin_addr) <= 0) {
    fprintf(stderr, "Invalid IP address\n");
    exit(1);
  }

  if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
    perror("socket problem");
    exit(1);
  }

  if (write(1, "Enter string\n", 13) < 0) {
    perror("write");
    exit(1);
  }

  while ((n = read(0, sendline, bufsize)) > 0) {
    if (sendto(sockfd, sendline, n, 0,
               (struct sockaddr *)&servaddr,
               sizeof(servaddr)) == -1) {
      perror("sendto problem");
      exit(1);
    }

    if ((n = recvfrom(sockfd, recvline, bufsize,
                      0, NULL, NULL)) == -1) {
      perror("recvfrom problem");
      exit(1);
    }

    recvline[n] = '\0';

    printf("REPLY FROM SERVER= %s\n", recvline);
  }

  if (n < 0) {
    perror("read");
    exit(1);
  }

  close(sockfd);
  return 0;
}
