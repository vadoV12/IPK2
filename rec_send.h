#ifndef RECV_SEND_H
#define RECV_SEND_H

#include "config.h"  
#include <stdio.h>

int sendFILE(int socketUDP,FILE *file,struct config *config);
int recvFILE(int socketUDP,FILE *file);

#endif