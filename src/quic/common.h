#ifndef QCOMMON_H
#define QCOMMON_H

#include <msquic.h>

int get_connection_address(const QUIC_API_TABLE *msquic, HQUIC conn, char *buf,
                           size_t buflen);

#endif
