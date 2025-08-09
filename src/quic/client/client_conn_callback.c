#include "client.h"

QUIC_STATUS client_conn_callback(HQUIC conn, void *ctx,
                                 QUIC_CONNECTION_EVENT *event) {

    QuicClient *client = (QuicClient *)ctx;
    if (!client) {
        printf("client_conn_callback: failed to cast ctx to QuicClient*\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    if (event->Type == QUIC_CONNECTION_EVENT_CONNECTED) {
        // const char *SslKeyLogFile = getenv(SslKeyLogEnvVar);
        // if (SslKeyLogFile != NULL) {
        // WriteSslKeyLogFile(SslKeyLogFile, &ClientSecrets);
    }

    switch (event->Type) {
    case QUIC_CONNECTION_EVENT_CONNECTED:
        //
        // The handshake has completed for the connection.
        //
        printf("[conn][%p] Connected\n", conn);
        ClientSend(client, conn);
        break;
    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_TRANSPORT:
        //
        // The connection has been shut down by the transport. Generally, this
        // is the expected way for the connection to shut down with this
        // protocol, since we let idle timeout kill the connection.
        //
        if (event->SHUTDOWN_INITIATED_BY_TRANSPORT.Status ==
            QUIC_STATUS_CONNECTION_IDLE) {
            printf("[conn][%p] Successfully shut down on idle.\n", conn);
        } else {
            printf("[conn][%p] Shut down by transport, 0x%x\n", conn,
                   event->SHUTDOWN_INITIATED_BY_TRANSPORT.Status);
        }
        break;
    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_PEER:
        //
        // The connection was explicitly shut down by the peer.
        //
        printf("[conn][%p] Shut down by peer, 0x%llu\n", conn,
               (unsigned long long)event->SHUTDOWN_INITIATED_BY_PEER.ErrorCode);
        break;
    case QUIC_CONNECTION_EVENT_SHUTDOWN_COMPLETE:
        //
        // The connection has completed the shutdown process and is ready to be
        // safely cleaned up.
        //
        printf("[conn][%p] All done\n", conn);
        if (!event->SHUTDOWN_COMPLETE.AppCloseInProgress) {
            client->MsQuic->ConnectionClose(conn);
        }
        break;
    case QUIC_CONNECTION_EVENT_RESUMPTION_TICKET_RECEIVED:
        //
        // A resumption ticket (also called New Session Ticket or NST) was
        // received from the server.
        //
        printf("[conn][%p] Resumption ticket received (%u bytes):\n", conn,
               event->RESUMPTION_TICKET_RECEIVED.ResumptionTicketLength);
        for (uint32_t i = 0;
             i < event->RESUMPTION_TICKET_RECEIVED.ResumptionTicketLength;
             i++) {
            printf(
                "%.2X",
                (uint8_t)event->RESUMPTION_TICKET_RECEIVED.ResumptionTicket[i]);
        }
        printf("\n");
        break;
    case QUIC_CONNECTION_EVENT_IDEAL_PROCESSOR_CHANGED:
        printf("[conn][%p] Ideal Processor is: %u, Partition Index %u\n", conn,
               event->IDEAL_PROCESSOR_CHANGED.IdealProcessor,
               event->IDEAL_PROCESSOR_CHANGED.PartitionIndex);
        break;
    default:
        break;
    }
    return QUIC_STATUS_SUCCESS;
}
