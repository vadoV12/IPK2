/**
 * @file ipk-rdt.c
 * @brief Main entry point for File Transfer over UDP
 * @author Andrej Vadovsky (xvadova00)
 */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include "config.h"
#include "parser.h"
#include "get_addr.h"
#include "create_socket.h"
#include "files.h"
#include "rec_send.h"
#include "filling_header.h"

/** @brief Global UDP socket file descriptor */
int socketUDP=-1;

/** @brief Global file */
FILE *file=NULL;

/**
 * @brief Signal handler for SIGINT and SIGTERM
 * @param sig Signal number (unused)
 * Closes all open sockets and pcap handles before exiting
 */
void destroyer(int sig) {
    (void)sig;
    if(socketUDP>=0) 
    {
        close(socketUDP);
    }
    if(file!=stdout && file!=stdin && file!=NULL)
    {
        fclose(file);
    }
    exit(0);
}

int main(int argc,char *argv[])
{
    struct config config;
    memset(&config,0,sizeof(config));
    config.timeout=1;
    if(parse(argc,argv,&config)==-1)
    {
        fprintf(stderr,"Error with parsing\n");
        return -1;
    }
    if(GetAddrForDomain(&config)!=STATUS_OK)
    {
        fprintf(stderr,"Problem with getting adress from domain\n");
        return EXIT_FAILURE;
    }
    struct addrinfo *server=config.server_info;
    if(server->ai_family==AF_INET)
    {
        socketUDP=createSocketUDP(&config);
        if(socketUDP==EXIT_FAILURE)
        {
            fprintf(stderr,"Problem with creating UDP socket\n");
            return EXIT_FAILURE;
        }
    }
    else
    {
        socketUDP=createSocketUDP6(&config);
        config.is_ipv6=1;
        if(socketUDP==EXIT_FAILURE)
        {
            fprintf(stderr,"Problem with creating UDP socket\n");
            return EXIT_FAILURE;
        }
    }
    if(config.is_server==1)
    {
        if(bind(socketUDP,(struct sockaddr *)server->ai_addr,server->ai_addrlen)==-1)
        {
            fprintf(stderr,"Error with bind\n");
            freeaddrinfo(config.server_info);
            close(socketUDP);
            return -1;
        }
    }
    if(config.is_client==1)
    {
        if(connect(socketUDP,(struct sockaddr *)server->ai_addr,server->ai_addrlen)==-1)
        {
            fprintf(stderr,"Error with connect\n");
            freeaddrinfo(config.server_info);
            close(socketUDP);
            return -1;
        }
    }
    file=openFILE(&config);
    if(file==NULL)
    {
        fprintf(stderr,"Error openning file\n");
        freeaddrinfo(config.server_info);
        close(socketUDP);
        return -1;
    }

    signal(SIGINT,destroyer);
    signal(SIGTERM,destroyer);

    if(config.is_server == 1) 
    {
        recvFILE(socketUDP,file);
    }
    if(config.is_client == 1) 
    {
        sendFILE(socketUDP,file,&config);
    }

    if(file!=stdout && file!=stdin)
    {
        fclose(file);
    }
    freeaddrinfo(config.server_info);
    close(socketUDP);
    return 0;
}