#include "nfclient.h"
#include <trfl.h>

#include <errno.h>
#include <netdb.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

void nfclient(char *remote_ip) {
    struct addrinfo *list;
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_PASSIVE;

    int result = getaddrinfo(remote_ip, "7779", &hints, &list);
    if (result != 0) {
        TRFL_DEFAULT_ERROR("getaddrinfo returned %d, gai_strerror = %s", result,
                           gai_strerror(result));
        return;
    }

    int sockfd = socket(list->ai_family, list->ai_socktype, list->ai_protocol);
    if (sockfd < 0) {
        perror("socket");
        TRFL_DEFAULT_ERROR("socket() failed, returned %d", sockfd);
        return;
    }

    int yes = 1;
    result = setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (result != 0) {
        perror("setsockopt");
        TRFL_DEFAULT_ERROR("setsockopt failed, returned %d, errno = %d", result,
                           errno);
        return;
    }

    char msg[] = "hello from client";
    size_t msg_len = sizeof(msg);
    for (;;) {
        int n = sendto(sockfd, msg, msg_len, 0,
                       (struct sockaddr *)list->ai_addr, list->ai_addrlen);

        if (n < 0) {
            TRFL_DEFAULT_ERROR("sendto returned %d", n);
            return;
        }

        TRFL_DEFAULT_INFO("sent %d bytes to server", n);

        char reply[2048] = {0};
        size_t reply_len = sizeof(reply);
        n = recvfrom(sockfd, reply, reply_len, 0,
                     (struct sockaddr *)list->ai_addr, &list->ai_addrlen);
        if (n < 0) {
            TRFL_DEFAULT_ERROR("recvfrom returned %d", n);
            return;
        }

        TRFL_DEFAULT_INFO("received %d bytes from server", n);
    }

    close(sockfd);
}
