#ifndef QCOMMON_H
#define QCOMMON_H

#include <msquic.h>

int get_connection_address(const QUIC_API_TABLE *msquic, HQUIC conn, char *buf,
                           size_t buflen);

int get_stream_id(const QUIC_API_TABLE *msquic, HQUIC stream, QUIC_UINT62 *id);

int get_conn_stats(const QUIC_API_TABLE *msquic, HQUIC conn,
                   QUIC_STATISTICS *stats);

int get_bidi_stream_count(const QUIC_API_TABLE *, HQUIC, uint16_t *);

enum REQ_MSG_TYPE { REQ_MSG_HOSTNAME, REQ_MSG_DATA };
typedef uint32_t REQ_MSG_TYPE;

typedef struct req_hostname_msg {
    uint32_t maxlen;
} req_hostname_msg;

typedef struct {
    int dummy;
} req_data_msg;

typedef struct {
    REQ_MSG_TYPE type;
    union {
        req_hostname_msg req_hostname_msg;
        req_data_msg req_data_msg;
    };
} req_msg;

enum REPLY_MSG_TYPE { REPLY_MSG_HOSTNAME, REPLY_MSG_DATA };
typedef uint32_t REPLY_MSG_TYPE;

typedef struct {
    char hostname[64];
} reply_hostname_msg;

typedef struct {
    uint32_t reply_count;
} reply_data_msg;

typedef struct {
    REPLY_MSG_TYPE type;
    union {
        reply_hostname_msg reply_hostname_msg;
        reply_data_msg reply_data_msg;
    };
} reply_msg;

#endif
