#ifndef NETFUN_OPTS_H
#define NETFUN_OPTS_H

#include <getopt.h>

typedef struct {
    int server;
    int client;
    char *remote;
    char *bind_ip;
    int num_clients;
    int dummy;
} netfun_args;

int parse_arguments(netfun_args *, int argc, char **argv);

#endif
