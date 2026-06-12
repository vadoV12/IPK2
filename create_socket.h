#ifndef CREATE_SOCKET_H
#define CREATE_SOCKET_H

#include "config.h"  
#include <netdb.h>

Status GetAddrForDomain(config *config);
int createSocketUDP();
int createSocketUDP6();

#endif