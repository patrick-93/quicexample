#ifndef QCOMMON_H
#define QCOMMON_H

#include <msquic.h>

int get_connection_address(const QUIC_API_TABLE *msquic, HQUIC conn, char *buf,
                           size_t buflen);

typedef struct req_hostname_msg {
    uint32_t maxlen;
} req_hostname_msg;

typedef struct {
    // to do - fill me out
} req_data_msg;

typedef struct {
    uint32_t type;
    union {
        req_hostname_msg req_hostname_msg;
        req_data_msg req_data_msg;
    };
} req_msg;

enum REQ_MSG_TYPE { REQ_HOSTNAME, REQ_DATA };

typedef struct {
    char hostname[64];
} reply_hostname_msg;

typedef struct {
    // to do - fill me out
} reply_data_msg;

typedef struct {
    uint32_t type;
    union {
        reply_hostname_msg reply_hostname_msg;
        reply_data_msg reply_data_msg;
    };
} reply_msg;

enum REPLY_MSG_TYPE { REPLY_HOSTNAME, REPLY_DATA };

#endif
