#include "../common.h"
#include "client.h"

QUIC_STATUS client_stream_callback(HQUIC stream, void *ctx,
                                   QUIC_STREAM_EVENT *event) {
    printf("\nclient_stream_callback: fired\n");
    QUIC_STATUS status = QUIC_STATUS_SUCCESS;
    QuicClient *client = (QuicClient *)ctx;
    if (!client) {
        printf(
            "client_stream_callback: failed to cast ctx to client pointer\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }
    if (!stream) {
        printf("client_stream_callback: stream is NULL\n");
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
        for (uint32_t i = 0; i < event->RECEIVE.BufferCount; ++i) {
            const QUIC_BUFFER *Buffer = &event->RECEIVE.Buffers[i];

            // cast the message into a req_msg
            req_msg *msg = (req_msg *)Buffer->Buffer;

            // allocate a reply buffer
            QUIC_BUFFER *reply_buf = malloc(sizeof(QUIC_BUFFER));
            reply_msg *reply_m = calloc(1, sizeof(reply_msg));
            reply_buf->Buffer = (uint8_t *)reply_m;
            reply_buf->Length = sizeof(reply_msg);

            // populate the reply buffer based off type of req_msg
            if (msg->type == REQ_MSG_HOSTNAME) {
                printf("client_stream_callback: received req_hostname msg\n");
                reply_m->type = REPLY_MSG_HOSTNAME;
                strcpy(reply_m->reply_hostname_msg.hostname,
                       client->opts.hostname);

            } else if (msg->type == REQ_MSG_DATA) {
                printf("client_stream_callback: received req_data msg\n");
                reply_m->type = REPLY_MSG_DATA;
                reply_m->reply_data_msg.reply_count = client->reply_count;

            } else {
                printf(
                    "client_stream_callback: unhandled request message type\n");
                free(reply_m);
                free(reply_buf);
                continue;
            }

            status = client->MsQuic->StreamSend(stream, reply_buf, 1,
                                                QUIC_SEND_FLAG_NONE, reply_buf);
            if (QUIC_FAILED(status)) {
                printf("client_stream_callback: failed to send reply message: "
                       "status = %d\n",
                       status);
                continue;
            }
            printf("client_stream_callback: StreamSend returned status %u\n",
                   status);
        }

        client->MsQuic->StreamReceiveComplete(stream,
                                              event->RECEIVE.TotalBufferLength);
        break;

    case QUIC_STREAM_EVENT_SEND_COMPLETE:
        printf("client_stream_callback: Stream send complete\n");
        if (!stream) {
            printf("client_stream_callback: stream is NULL\n");
        }

        // increment the reply counter
        client->reply_count++;

        /* NOTE: may not be needed at all?
status = client->MsQuic->StreamReceiveSetEnabled(stream, TRUE);
if (QUIC_FAILED(status)) {
printf("client_stream_callback: StreamReceiveSetEnabled failed, "
   "status = %u\n",
   status);
}
        */

        // free the malloc'ed buffer created in event QUIC_STREAM_EVENT_RECEIVE
        // if it's not null
        if (event->SEND_COMPLETE.ClientContext) {
            QUIC_BUFFER *buf =
                (QUIC_BUFFER *)event->SEND_COMPLETE.ClientContext;
            printf("Freeing buffer: Length=%u, Buffer=%p\n", buf->Length,
                   buf->Buffer);

            // Free the message data
            if (buf->Buffer) {
                reply_msg *msg = (reply_msg *)buf->Buffer;
                switch (msg->type) {
                case REPLY_MSG_HOSTNAME:
                    printf("freeing reply_msg with type of REPLY_HOSTNAME\n");
                    break;
                case REPLY_MSG_DATA:
                    printf("freeing reply_msg with type of REPLY_DATA\n");
                    break;
                default:
                    printf("freeing repl_msg with unhandled type: type = %d\n",
                           msg->type);
                }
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
        printf("client_stream_callback: unhandled event type: %d\n",
               event->Type);
        break;
    }

    return status;
}
