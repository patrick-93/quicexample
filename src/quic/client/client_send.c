#include "client.h"

void ClientSend(QuicClient *client, HQUIC Connection) {
    QUIC_STATUS Status;
    HQUIC Stream = NULL;
    uint8_t *SendBufferRaw;
    QUIC_BUFFER *SendBuffer;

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
    char temp_msg[] = "hello from client";
    char *msg = calloc(sizeof(temp_msg) + 1, sizeof(char));
    QUIC_BUFFER buf = {.Length = sizeof(temp_msg), .Buffer = (uint8_t *)msg};

    /*
SendBufferRaw = (uint8_t *)malloc(sizeof(QUIC_BUFFER) + SendBufferLength);
if (SendBufferRaw == NULL) {
    printf("SendBuffer allocation failed!\n");
    Status = QUIC_STATUS_OUT_OF_MEMORY;
    goto Error;
}
SendBuffer = (QUIC_BUFFER *)SendBufferRaw;
SendBuffer->Buffer = SendBufferRaw + sizeof(QUIC_BUFFER);
SendBuffer->Length = SendBufferLength;
    */

    printf("[strm][%p] Sending data...\n", Stream);

    //
    // Sends the buffer over the stream. Note the FIN flag is passed along with
    // the buffer. This indicates this is the last buffer on the stream and the
    // the stream is shut down (in the send direction) immediately after.
    //
    if (QUIC_FAILED(Status = client->MsQuic->StreamSend(
                        Stream, &buf, 1, QUIC_SEND_FLAG_FIN, msg))) {
        printf("StreamSend failed, 0x%x!\n", Status);
        free(SendBufferRaw);
        goto Error;
    }
    printf("after StreamSend\n");

Error:

    if (QUIC_FAILED(Status)) {
        client->MsQuic->ConnectionShutdown(
            Connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, 0);
    }
}
