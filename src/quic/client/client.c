#include "client.h"
#include <stdio.h>

#define PORT 9977
#define IDLE_TIMEOUT 10000

uint32_t SendBufferLength = 100;

/*
1. make the QUIC_SETTINGS struct - quic protocol settings

2. make the QUIC_CREDENTIAL_CONFIG struct - certs stuff

3. use MsQuic->ConfigurationOpen
    - sets the HQUIC registration struct

4. use MsQuic->ConfigurationLoadCredential
    - adds the cert into the HQUIC configuration struct

5. Create an HQUIC Connection struct and use MsQuic->ConnectionOpen
   to set the Client connection callback function

6. example shows setting a 'Resumption' parameter on the client connection,
   not sure if this is needed yet or not?

7. use MsQuic->ConnectionStart to start the connection to a host:port

8. Callback function takes over from here
*/

int main(void) {
    printf("qclient started\n");
}
