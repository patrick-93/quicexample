#include "common.h"
#include "msquic.h"

int get_connection_address(const QUIC_API_TABLE *msquic, HQUIC conn, char *buf,
                           size_t buflen) {
    QUIC_ADDR remote = {0};
    uint32_t sz = sizeof(remote);
    QUIC_STATUS status =
        msquic->GetParam(conn, QUIC_PARAM_CONN_REMOTE_ADDRESS, &sz, &remote);
    if (QUIC_FAILED(status)) {
        printf("failed to get remote address from connection: status = %d\n",
               status);
        return -1;
    }

    if (remote.Ip.sa_family == AF_INET) {
        const char *result =
            inet_ntop(AF_INET, &remote.Ipv4.sin_addr, buf, buflen);
        if (!result) {
            printf("inet_ntop failed to convert address to string\n");
            return -1;
        }
    } else if (remote.Ip.sa_family == AF_INET6) {
        const char *result =
            inet_ntop(AF_INET6, &remote.Ipv6.sin6_addr, buf, buflen);
        if (!result) {
            printf("inet_ntop failed to convert address to string\n");
            return -1;
        }
    } else {
        printf("failed to get remote address: address family is not IPv4 or "
               "IPv6, family = %d\n",
               remote.Ip.sa_family);
        return -1;
    }
    return 0;
}

int get_stream_id(const QUIC_API_TABLE *msquic, HQUIC stream, QUIC_UINT62 *id) {
    if (!msquic) {
        return -1;
    }

    if (!stream) {
        return -1;
    }

    uint32_t id_len = sizeof(QUIC_UINT62);

    QUIC_STATUS status =
        msquic->GetParam(stream, QUIC_PARAM_STREAM_ID, &id_len, &id);
    if (QUIC_FAILED(status)) {
        return -1;
    }
    QUIC_STATISTICS stats;

    return 0;
}

int get_conn_stats(const QUIC_API_TABLE *msquic, HQUIC conn,
                   QUIC_STATISTICS *stats) {
    uint32_t stats_len = sizeof(QUIC_STATISTICS);
    return msquic->GetParam(conn, QUIC_PARAM_CONN_STATISTICS, &stats_len,
                            stats);
}

int get_bidi_stream_count(const QUIC_API_TABLE *msquic, HQUIC conn,
                          uint16_t *count) {

    uint32_t sz = sizeof(count);
    QUIC_STATUS status = msquic->GetParam(
        conn, QUIC_PARAM_CONN_LOCAL_BIDI_STREAM_COUNT, &sz, count);
    if (QUIC_FAILED(status)) {
        return status;
    }
    return 0;
}
