#ifndef CONFIG_H
#define CONFIG_H
#include <stdbool.h>
#include <stdint.h>
#include <netinet/in.h>
#include <netdb.h>

typedef struct config{
    int port;                   //number of port
    char add_host[1000];        //adress
    char out_in[1000];          //file name
    int timeout;                //time interval if nothing happens program ends
    bool is_server;
    bool is_client;
    struct addrinfo *server_info;
    bool is_ipv6;
}config;

typedef struct socketHeader{
    uint32_t id;                //unique session identifier
    uint32_t seq;               //number of packet send
    uint32_t ack;               //number of packet received
    uint16_t checksum;
    uint16_t type;
    uint16_t data_size;
    char data[1100];
}socketHeader;

typedef enum
{
    STATUS_OK,
    STATUS_ERROR,
    STATUS_AGAIN,
} Status;

#endif