#include "../common.h"
#include "server.h"
#include <pthread.h>

QUIC_STATUS qserver_new_client(QuicServer *server, HQUIC conn) {
    // create the client connection struct and add the connection
    ClientConn *client = calloc(1, sizeof(ClientConn));
    if (!client) {
        printf("failed to allocate memory for ClientConn*\n");
        goto Error;
    }

    QUIC_UINT62 id1;
    int result = get_stream_id(server->MsQuic, client->state_stream, &id1);
    printf("stream id right after allocating = %lu, stream = [%p]\n", id1,
           client->state_stream);

    client->conn = conn;
    pthread_mutex_init(&client->mu, NULL);

    // create the server_stream_ctx used to pass ctx to the stream callback
    server_stream_ctx *ctx = calloc(1, sizeof(server_stream_ctx));
    if (!ctx) {
        printf("failed to allocate memory for server_stream_ctx*\n");
        goto Error;
    }
    ctx->client = client;
    ctx->server = server;
    ctx->type = QSERVER_STREAM_TYPE_STATE;

    // add the client struct to the server's list of clients and set
    // the client's server_idx field
    server->clients[server->client_count] = client;
    client->server_idx = server->client_count;

    // increment the server's client_count
    server->client_count++;

    // call open stream
    QUIC_STATUS status =
        server->MsQuic->StreamOpen(conn, QUIC_STREAM_OPEN_FLAG_NONE,
                                   stream_callback, ctx, &client->state_stream);
    if (QUIC_FAILED(status)) {
        printf("qserver failed to open stream, status = %u\n", status);
        goto Error;
    }

    printf("debug | after StreamOpen, status = %d\n", status);

    // call stream start
    status = server->MsQuic->StreamStart(client->state_stream,
                                         QUIC_STREAM_START_FLAG_NONE);
    if (QUIC_FAILED(status)) {
        printf("qserver failed to start stream, status = %u\n", status);
        goto Error;
    }
    QUIC_UINT62 id;
    result = get_stream_id(server->MsQuic, client->state_stream, &id);

    printf("debug | after StreamStart, status = %d, stream id = %lu, stream = "
           "[%p]\n",
           status, id, client->state_stream);

    // call stream send
    req_msg *msg = malloc(sizeof(req_msg));
    if (!msg) {
        printf("qserver: malloc failed allocating req_msg\n");
        status = QUIC_STATUS_OUT_OF_MEMORY;
        goto Error;
    }

    printf("debug | after malloc of req_msg, status = %d\n", status);
    msg->type = REQ_MSG_HOSTNAME;
    msg->req_hostname_msg.maxlen = 64;

    QUIC_BUFFER *buf = malloc(sizeof(QUIC_BUFFER));
    if (!buf) {
        printf("qserver: malloc failed\n");
        status = QUIC_STATUS_OUT_OF_MEMORY;
        goto Error;
    }

    printf("debug | after malloc of quic buffer, status = %d\n", status);

    buf->Length = sizeof(req_msg);
    buf->Buffer = (uint8_t *)msg;

    status = server->MsQuic->StreamSend(client->state_stream, buf, 1,
                                        QUIC_SEND_FLAG_NONE, buf);
    if (QUIC_FAILED(status)) {
        printf("failed to send req_hostname_msg, status = %u\n", status);
        goto Error;
    }
    printf("debug | after StreamSend, status = %d\n", status);
    return status;

Error:
    printf("qserver_new_client hit error: status = %d\n", status);
    server->MsQuic->StreamClose(client->state_stream);
    server->MsQuic->ConnectionClose(conn);
    if (client) {
        free(client);
    }

    if (buf) {
        free(buf);
    }

    if (msg) {
        free(msg);
    }

    if (ctx) {
        free(ctx);
    }

    return status;
}

QUIC_STATUS QUIC_API stream_callback(HQUIC stream, void *ctx,
                                     QUIC_STREAM_EVENT *event) {
    printf("\nstream_callback: fired, stream = [%p]\n", stream);
    QUIC_STATUS status = QUIC_STATUS_SUCCESS;
    server_stream_ctx *stream_ctx = (server_stream_ctx *)ctx;

    if (!stream_ctx) {
        printf("stream_callback: failed to cast ctx to QuicServer*\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    switch (event->Type) {
    case QUIC_STREAM_EVENT_START_COMPLETE:
        printf("stream_callback: Stream start complete\n");
        break;

    case QUIC_STREAM_EVENT_RECEIVE:
        printf("stream_callback: Received %lu bytes on stream, buffer count = "
               "%u\n",
               event->RECEIVE.TotalBufferLength, event->RECEIVE.BufferCount);

        // Echo the received data back to client
        for (uint32_t i = 0; i < event->RECEIVE.BufferCount; ++i) {
            const QUIC_BUFFER *Buffer = &event->RECEIVE.Buffers[i];
            // printf("Data: %.*s\n", (int)Buffer->Length, (char
            // *)Buffer->Buffer);
            reply_msg *msg = (reply_msg *)Buffer->Buffer;
            if (!msg) {
                printf(
                    "stream_callback: failed to cast buffer into reply_msg*\n");
                status = QUIC_STATUS_INVALID_PARAMETER;
                return status;
            }

            if (msg->type == REPLY_MSG_HOSTNAME) {

                printf("stream_callback: received REPLY_HOSTNAME msg, hostname "
                       "= %s\n",
                       msg->reply_hostname_msg.hostname);

                // get the length of the hostname and allocate space in the
                // ClientConn struct's hostname field
                size_t hostname_len = strlen(msg->reply_hostname_msg.hostname);
                stream_ctx->client->hostname =
                    calloc(hostname_len + 1, sizeof(char));
                if (!stream_ctx->client->hostname) {
                    printf("stream_callback: failed to allocate memory for "
                           "hostname\n");
                    status = QUIC_STATUS_OUT_OF_MEMORY;
                    break;
                }

                // copy the hostname into the ClientConn.hostname field
                char *result =
                    strncpy(stream_ctx->client->hostname,
                            msg->reply_hostname_msg.hostname, hostname_len);
                if (!result) {
                    printf("stream_callback: strncpy of hostname failed\n");
                }
            } else if (msg->type == REPLY_MSG_DATA) {
                uint32_t count = msg->reply_data_msg.reply_count;
                stream_ctx->client->state_waiting = 0;
                printf("stream_callback: received REPLY_MSG_DATA, setting "
                       "state_waiting to 0, count = %u\n",
                       count);
            }
        }
        stream_ctx->server->MsQuic->StreamReceiveComplete(
            stream, event->RECEIVE.TotalBufferLength);
        break;

    case QUIC_STREAM_EVENT_SEND_COMPLETE:
        printf("stream_callback: Stream send complete, canceled status = %u\n",
               event->SEND_COMPLETE.Canceled);

        /*
status =
stream_ctx->server->MsQuic->StreamReceiveSetEnabled(stream, TRUE);
printf("status after StreamREceiveSetEnabled: %u\n", status);
if (QUIC_FAILED(status)) {
printf("client_stream_callback: StreamReceiveSetEnabled failed, "
   "status = %u\n",
   status);
}
        */

        // free the malloc'ed buffer created in event QUIC_STREAM_EVENT_RECEIVE
        // if it's not null
        if (event->SEND_COMPLETE.ClientContext) {
            // free(event->SEND_COMPLETE.ClientContext);
            QUIC_BUFFER *buf =
                (QUIC_BUFFER *)event->SEND_COMPLETE.ClientContext;
            printf("stream_callback: attempting to free buffer: length = %u, "
                   "Buffer = %p\n",
                   buf->Length, buf->Buffer);

            if (buf->Buffer) {
                req_msg *msg = (req_msg *)buf->Buffer;
                switch (msg->type) {
                case REQ_MSG_HOSTNAME:
                    printf("stream_callback: freeing req_msg with type "
                           "REQ_MSG_HOSTNAME\n");
                    break;
                case REQ_MSG_DATA:
                    printf("stream_callback: freeing req_msg with type "
                           "REQ_MSG_DATA\n");
                    break;
                default:
                    printf("stream_callback: freeing req_msg with unhandled "
                           "type: type = %d\n",
                           msg->type);
                }
                free(buf->Buffer);
            }

            free(buf);
        }
        break;

    case QUIC_STREAM_EVENT_PEER_SEND_SHUTDOWN:
        printf("stream_callback: Peer shut down stream send\n");
        break;

    case QUIC_STREAM_EVENT_PEER_SEND_ABORTED:
        printf("stream_callback: Peer aborted stream send\n");
        break;

    case QUIC_STREAM_EVENT_SHUTDOWN_COMPLETE:
        printf("stream_callback: Stream shutdown complete\n");
        if (stream) {
            stream_ctx->server->MsQuic->StreamClose(stream);
        }
        break;

    case QUIC_STREAM_EVENT_PEER_RECEIVE_ABORTED:
        printf("stream_callback: |UNHANDLED| stream peer receive aborted\n");
        break;

    case QUIC_STREAM_EVENT_SEND_SHUTDOWN_COMPLETE:
        printf("stream_callback: |UNHANDLED| send shutdown complete\n");
        break;

    case QUIC_STREAM_EVENT_PEER_ACCEPTED:
        printf("stream_callback: |UNHANDLED| peer accepted\n");
        break;

    case QUIC_STREAM_EVENT_CANCEL_ON_LOSS:
        printf("stream_callback: |UNHANDLED| cancel on loss\n");
        break;

    case QUIC_STREAM_EVENT_IDEAL_SEND_BUFFER_SIZE:
        printf("stream_callback: ideal send buffer size event\n");
        break;

    default:
        printf("stream_callback: |UNHANDLED| unhandled event type: %d\n",
               event->Type);
        break;
    }

    return QUIC_STATUS_SUCCESS;
}

// connection callback function
QUIC_STATUS QUIC_API conn_callback(HQUIC conn, void *ctx,
                                   QUIC_CONNECTION_EVENT *event) {
    printf("\nconn_callback: fired, conn = [%p]\n", conn);
    QuicServer *server = (QuicServer *)ctx;

    QUIC_STATUS status = QUIC_STATUS_SUCCESS;

    if (!server) {
        printf("conn_callback: failed to cast ctx into QuicServer*\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    QUIC_ADDR remote = {0};

    switch (event->Type) {
    case QUIC_CONNECTION_EVENT_CONNECTED:
        status = server->MsQuic->ConnectionSendResumptionTicket(
            conn, QUIC_SEND_RESUMPTION_FLAG_NONE, 0, NULL);
        if (QUIC_FAILED(status)) {
            printf("conn_callback: ConnectionSendResumptionTicket failed, "
                   "returned %d\n",
                   status);
            return status;
        }

        char remote[INET6_ADDRSTRLEN] = {0};
        int result = get_connection_address(server->MsQuic, conn, remote,
                                            INET6_ADDRSTRLEN);
        if (result != 0) {
            printf("conn_callback: failed to get conn address, result = %d\n",
                   result);
        }

        printf("conn_callback: Client [%s] connected successfully\n", remote);
        status = qserver_new_client(server, conn);
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_TRANSPORT:
        if (event->SHUTDOWN_INITIATED_BY_TRANSPORT.Status ==
            QUIC_STATUS_CONNECTION_IDLE) {
            printf("conn_callback: Connection idle timeout\n");
        } else {
            printf("conn_callback: Connection shutdown by transport, 0x%x\n",
                   event->SHUTDOWN_INITIATED_BY_TRANSPORT.Status);
        }
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_PEER:
        printf("conn_callback: Connection shutdown by peer, 0x%llu\n",
               (unsigned long long)event->SHUTDOWN_INITIATED_BY_PEER.ErrorCode);
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_COMPLETE:
        printf("conn_callback: Connection shutdown complete\n");
        server->MsQuic->ConnectionClose(conn);
        break;

    case QUIC_CONNECTION_EVENT_PEER_STREAM_STARTED:
        printf("conn_callback: Peer started new stream, THIS IS AN ERROR AND "
               "SHOULD NOT HAPPEN\n");

        break;

    case QUIC_CONNECTION_EVENT_RESUMED:
        printf("Connection resumed\n");
        break;

    default:
        printf("conn_callback: unhandled event type = %d\n", event->Type);
        break;
    }

    return QUIC_STATUS_SUCCESS;
}

// listener callback function, used in quicserver_start
QUIC_STATUS listen_callback(HQUIC listener, void *ctx,
                            QUIC_LISTENER_EVENT *event) {
    printf("listener callback fired\n");
    QuicServer *server = (QuicServer *)ctx;
    if (!server) {
        printf("listen_callback: failed to cast ctx to QuicServer*\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    // set status to bad, returning a QUIC_STATUS_SUCCESS tells MsQuic
    // something about connection is accepted I think?
    QUIC_STATUS status = QUIC_STATUS_NOT_SUPPORTED;

    // handle the available event types
    switch (event->Type) {

    // new connection event
    case QUIC_LISTENER_EVENT_NEW_CONNECTION:
        printf("listen_callback: new connection, conn = [%p]\n",
               event->NEW_CONNECTION.Connection);

        // set the callback handler for the connection
        server->MsQuic->SetCallbackHandler(event->NEW_CONNECTION.Connection,
                                           conn_callback, server);

        status = server->MsQuic->ConnectionSetConfiguration(
            event->NEW_CONNECTION.Connection, server->Configuration);
        if (status != 0) {
            return status;
        }

        status = QUIC_STATUS_SUCCESS;
        break;
    case QUIC_LISTENER_EVENT_STOP_COMPLETE:
        printf("listen_callback: event = stop_complete\n");
    default:
        printf("listen_callback: unhandled event type: %d\n", event->Type);
    }

    return status;
}
