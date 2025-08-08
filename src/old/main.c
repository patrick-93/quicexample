#include "nfclient.h"
#include "nfopts.h"
#include "nfserver.h"

#include <stdio.h>
#include <stdlib.h>
#include <trfl.h>

void setupTrfl(void) {
    trfl_logger_opts opts = {.filename = NULL,
                             .roll = 0,
                             .level = TRFL_LEVEL_DEBUG,
                             .template_len = 2048};
    trfl_init(opts);
}

int main(int argc, char **argv) {
    setupTrfl();
    TRFL_DEFAULT_INFO("netfun logger initialized", NULL);

    netfun_args args = {0};
    int result = parse_arguments(&args, argc, argv);
    if (result < 0) {
        TRFL_DEFAULT_ERROR("parse_arguments failed, return code: %d", result);
        exit(result);
    }

    if (args.server) {
        // pass bind ip here
        nfserver();
    } else if (args.client) {
        nfclient(args.remote);
    } else {
        TRFL_DEFAULT_ERROR("must use either -c/--client or -s/--server", NULL);
    }

    trfl_end();
    return 0;
}
