#include "client.h"

QUIC_STATUS client_stream_callback(HQUIC stream, void *ctx,
                                   QUIC_STREAM_EVENT *event) {
    printf("client_stream_callback: fired\n");
    QUIC_STATUS status = QUIC_STATUS_SUCCESS;
    QuicClient *client = (QuicClient *)ctx;
    if (!client) {
        printf(
            "client_stream_callback: failed to cast ctx to client pointer\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    switch (event->Type) {
    case QUIC_STREAM_EVENT_START_COMPLETE:
        printf("client_stream_callback: Stream start complete\n");
        break;

    case QUIC_STREAM_EVENT_RECEIVE:
        printf("client_stream_callback: Received %lu bytes on stream, buffer "
               "count = %u\n",
               event->RECEIVE.TotalBufferLength, event->RECEIVE.BufferCount);

        // Echo the received data back to client
        /*
for (uint32_t i = 0; i < event->RECEIVE.BufferCount; ++i) {
    const QUIC_BUFFER *Buffer = &event->RECEIVE.Buffers[i];
    printf("Data: %.*s\n", (int)Buffer->Length, (char *)Buffer->Buffer);

    // Send echo response
    // QUIC_BUFFER SendBuffer = {Buffer->Length, Buffer->Buffer};

    uint8_t *copied_data = malloc(Buffer->Length);
    if (!copied_data) {
        printf("client_stream_callback: failed to allocate memory for "
               "send "
               "buffer\n");
        return QUIC_STATUS_OUT_OF_MEMORY;
    }
    memcpy(copied_data, Buffer->Buffer, Buffer->Length);
    QUIC_BUFFER SendBuffer = {.Length = Buffer->Length,
                              .Buffer = copied_data};
    status = server->MsQuic->StreamSend(
        Stream, &SendBuffer, 1, QUIC_SEND_FLAG_NONE, copied_data);
    if (QUIC_FAILED(status)) {
        printf("client_stream_callback: StreamSend failed: 0x%x\n",
               status);
        free(copied_data);
        return status;
    }
}
                */
        break;

    case QUIC_STREAM_EVENT_SEND_COMPLETE:
        printf("client_stream_callback: Stream send complete\n");

        // free the malloc'ed buffer created in event QUIC_STREAM_EVENT_RECEIVE
        // if it's not null
        if (event->SEND_COMPLETE.ClientContext) {
            QUIC_BUFFER *buf =
                (QUIC_BUFFER *)event->SEND_COMPLETE.ClientContext;
            printf("Freeing buffer: Length=%u, Buffer=%p\n", buf->Length,
                   buf->Buffer);

            // Free the message data
            if (buf->Buffer) {
                free(buf->Buffer);
            }

            // Free the buffer structure itself
            free(buf);
            // free(event->SEND_COMPLETE.ClientContext);
        }
        break;

    case QUIC_STREAM_EVENT_PEER_SEND_SHUTDOWN:
        printf("client_stream_callback: Peer shut down stream send\n");
        break;

    case QUIC_STREAM_EVENT_PEER_SEND_ABORTED:
        printf("client_stream_callback: Peer aborted stream send\n");
        break;

    case QUIC_STREAM_EVENT_SHUTDOWN_COMPLETE:
        printf("client_stream_callback: Stream shutdown complete\n");
        client->MsQuic->StreamClose(stream);
        break;

    default:
        printf("client_stream_callback: hit default event case\n");
        break;
    }

    return status;
}
