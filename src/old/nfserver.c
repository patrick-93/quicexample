#include "nfserver.h"
#include <netinet/in.h>
#include <trfl.h>

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define msgbuf_size 2048

void *get_in_addr(struct sockaddr_storage *ss) {
    struct sockaddr *sa = (struct sockaddr *)ss;
    if (!ss) {
        return NULL;
    }

    if (sa->sa_family == AF_INET) {
        return &((struct sockaddr_in *)ss)->sin_addr;
    } else {
        return &((struct sockaddr_in6 *)ss)->sin6_addr;
    }
}

void nfserver(void) {
    struct addrinfo *list;
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_PASSIVE;

    int result = getaddrinfo("10.0.1.201", "7779", &hints, &list);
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

    result = bind(sockfd, list->ai_addr, list->ai_addrlen);
    if (result != 0) {
        perror("bind");
        TRFL_DEFAULT_ERROR("bind failed, returned %d, errno = %d", result,
                           errno);
        return;
    }

    freeaddrinfo(list);

    unsigned long counter = 0;

    struct timespec start = {0};
    clock_gettime(CLOCK_REALTIME, &start);

    for (;;) {
        struct sockaddr_storage remote = {0};     // holds remote device
        socklen_t remote_len = sizeof(remote);    // used for recvfrom call
        char msgbuf[msgbuf_size] = {0};           // holds incoming bytes
        char remote_addr[INET6_ADDRSTRLEN] = {0}; // holds string remote ip

        int n = recvfrom(sockfd, msgbuf, msgbuf_size, 0,
                         (struct sockaddr *)&remote, &remote_len);
        if (n == -1) {
            perror("recvfrom");
            TRFL_DEFAULT_ERROR("recvfrom failed with return=%d, errno=%d", n,
                               errno);
            return;
        }

        const char *str_result =
            inet_ntop(remote.ss_family, get_in_addr(&remote), remote_addr,
                      INET6_ADDRSTRLEN);
        if (!str_result) {
            TRFL_DEFAULT_ERROR(
                "inet_ntop failed to convert remote address to usable string",
                NULL);
        }

        TRFL_DEFAULT_INFO("[%s] msg = |%s|", remote_addr, msgbuf);

        char reply[] = "hello back from server";
        size_t reply_len = sizeof(reply);
        n = sendto(sockfd, reply, reply_len, 0, (struct sockaddr *)&remote,
                   remote_len);
        TRFL_DEFAULT_INFO("replied with %d bytes to %s, counter = %lu", n,
                          remote_addr, counter);

        counter++;

        if (counter == 100000) {
            break;
        }
    }
    struct timespec end = {0};
    clock_gettime(CLOCK_REALTIME, &end);

    printf("elapsed %lu seconds, %lu nanos\n", end.tv_sec - start.tv_sec,
           end.tv_nsec - start.tv_nsec);

    close(sockfd);

    return;
}
