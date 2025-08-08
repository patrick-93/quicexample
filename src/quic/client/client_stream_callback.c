#include "client.h"

QUIC_STATUS client_stream_callback(HQUIC stream, void *ctx,
                                   QUIC_STREAM_EVENT *event) {
    return QUIC_STATUS_SUCCESS;
}
