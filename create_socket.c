#include "create_socket.h"
#include <sys/socket.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/time.h>
/**
 * @brief Creates a standard UDP socket for IPv4 communication
 * @param config Pointer to configuration structure containing timeout value
 * @return Socket file descriptor or EXIT_FAILURE on error
 */
int createSocketUDP(struct config *config)
{
    int sock=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(sock<0) 
    {
        return EXIT_FAILURE;
    }
    struct timeval time;
    time.tv_sec=config->timeout;
    time.tv_usec=0;
    // SO_RCVTIME: Time limit for recv
    setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,&time,sizeof(time));
    return sock;
}

/**
 * @brief Creates a standard UDP socket for IPv6 communication
 * @param config Pointer to configuration structure containing timeout value
 * @return Socket file descriptor or EXIT_FAILURE on error
 */
int createSocketUDP6(struct config *config)
{
    int sock=socket(AF_INET6,SOCK_DGRAM,IPPROTO_UDP);
    if(sock<0) 
    {
        return EXIT_FAILURE;
    }
    int off=0;
    struct timeval time;
    time.tv_sec=config->timeout;
    time.tv_usec=0;
    //IPV6_V6ONLY:socket can accept IPv4 communication
    setsockopt(sock,IPPROTO_IPV6,IPV6_V6ONLY,&off,sizeof(int));
    //SO_RCVTIMEO:same as IPV4
    setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,&time,sizeof(time));
    return sock;
}