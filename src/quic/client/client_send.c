#include "client.h"

void ClientSend(QuicClient *client, HQUIC Connection) {
    QUIC_STATUS Status;
    HQUIC Stream = NULL;
    char *msg = NULL;

    //
    // Create/allocate a new bidirectional stream. The stream is just allocated
    // and no QUIC stream identifier is assigned until it's started.
    //
    if (QUIC_FAILED(Status = client->MsQuic->StreamOpen(
                        Connection, QUIC_STREAM_OPEN_FLAG_NONE,
                        client_stream_callback, client, &Stream))) {
        printf("StreamOpen failed, 0x%x!\n", Status);
        goto Error;
    }

    printf("[strm][%p] Starting...\n", Stream);

    //
    // Starts the bidirectional stream. By default, the peer is not notified of
    // the stream being started until data is sent on the stream.
    //
    if (QUIC_FAILED(Status = client->MsQuic->StreamStart(
                        Stream, QUIC_STREAM_START_FLAG_NONE))) {
        printf("StreamStart failed, 0x%x!\n", Status);
        client->MsQuic->StreamClose(Stream);
        goto Error;
    }

    //
    // Allocates and builds the buffer to send over the stream.
    //
    const char temp_msg[] = "hello from client";
    size_t msg_len = strlen(temp_msg); // Use strlen for actual length

    msg = malloc(msg_len + 1); // +1 for null terminator
    if (msg == NULL) {
        printf("Message buffer allocation failed!\n");
        Status = QUIC_STATUS_OUT_OF_MEMORY;
        goto Error;
    }

    strcpy(msg, temp_msg);
    printf("msg = %s (len=%zu)\n", msg, msg_len);

    // Allocate the QUIC_BUFFER on the heap to ensure it stays valid
    QUIC_BUFFER *buf = malloc(sizeof(QUIC_BUFFER));
    if (buf == NULL) {
        printf("Buffer structure allocation failed!\n");
        Status = QUIC_STATUS_OUT_OF_MEMORY;
        goto Error;
    }

    buf->Length = (uint32_t)msg_len; // Cast to uint32_t explicitly
    buf->Buffer = (uint8_t *)msg;

    printf("Buffer details: Length=%u, Buffer=%p\n", buf->Length, buf->Buffer);

    printf("[strm][%p] Sending data...\n", Stream);

    //
    // Sends the buffer over the stream. Note the FIN flag is passed along with
    // the buffer. This indicates this is the last buffer on the stream and the
    // the stream is shut down (in the send direction) immediately after.
    //
    if (QUIC_FAILED(Status = client->MsQuic->StreamSend(
                        Stream, buf, 1, QUIC_SEND_FLAG_FIN, buf))) {
        printf("StreamSend failed, 0x%x!\n", Status);
        goto Error;
    }
    printf("after StreamSend\n");

    // If we reach here successfully, both msg and buf will be freed in the
    // stream callback when QUIC_STREAM_EVENT_SEND_COMPLETE is received
    return;

Error:
    // Clean up on error
    if (msg) {
        free(msg);
    }

    if (QUIC_FAILED(Status)) {
        client->MsQuic->ConnectionShutdown(
            Connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, 0);
    }
}
