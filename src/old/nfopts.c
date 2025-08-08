#include "nfopts.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

int dummy_number = 77;
struct option longopts[] = {{"server", no_argument, 0, 's'},
                            {"client", no_argument, 0, 'c'},
                            {"remote", required_argument, 0, 'r'},
                            {"bindip", required_argument, 0, 'b'},
                            {"num-clients", required_argument, 0, 'n'},
                            {"dummy", no_argument, &dummy_number, 0},
                            {NULL, 0, 0, 0}};

char *optstring = "scr:b:n:";

int parse_arguments(netfun_args *args, int argc, char **argv) {
    while (1) {

        int opt_index = 0;
        int result = getopt_long(argc, argv, optstring, longopts, &opt_index);

        // handle getopt parsed all options
        if (result == -1) {
            return 0;
        }

        // handle getopt returned unknown
        if (result == '?') {
            return -1;
        }

        switch (result) {
        case 0: {
            printf("long opt %s\n", longopts[opt_index].name);
            break;
        }
        case 's': {
            args->server = 1;
            break;
        }

        case 'c': {
            args->client = 1;
            break;
        }

        case 'r': {
            args->remote = optarg;
            break;
        }

        case 'b': {
            args->bind_ip = optarg;
            break;
        }

        case 'n': {
            errno = 0;
            long n = strtol(optarg, NULL, 10);
            if (errno != 0) {
                perror("strtol");
                return -1;
            }
            args->num_clients = n;
            break;
        }

        default:
            printf("parse_arguments unhandled case '%c'\n", result);
        }
    }
    return 0;
}
