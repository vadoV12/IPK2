/**
 * @file parser.c
 * @brief Command line argument parser for RDT
 * @author Andrej Vadovsky (xvadova00)
 */
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pcap.h>

/** @brief Long options definition for getopt_long */
static struct option long_options[] = {
    {"help", no_argument, 0, 'h'},
    {0, 0, 0, 0}  
};

/**
 * @brief Parses command line arguments.
 * 
 * @param argc   Argument count from main.
 * @param argv   Argument vector from main.
 * @param config Pointer to the configuration structure to fill.
 * @return 0 on success, -1 on error or missing mandatory arguments.
 */

int parse(int argc,char *argv[],struct config *config)
{
    int opt;
    /* Main loop for short and long options */
    while((opt=getopt_long(argc,argv,":i:a:p:w:ho:cs",long_options,NULL))!=-1)
    {
        switch(opt)
        {
            case 'i':
            {
               strncpy(config->out_in,optarg,999);
               break;
            }
            case 'o':
            {
               strncpy(config->out_in,optarg,999);
               break;
            }
            case 'c':
            {
                if(config->is_server==1)
                {
                    return -1;
                }
                config->is_client=1;
                break;
            }
            case 's':
            {
                if(config->is_client==1)
                {
                    return -1;
                }
                config->is_server=1;
                break;
            }
            case 'p':
            {
                config->port=atoi(optarg);
                break;
            }
            case 'a':
            {
                strncpy(config->add_host,optarg,999);
                break;
            }
            case 'w':
            {
                config->timeout=atoi(optarg);
                break;
            }
            case 'h':
            {
                printf("-s starts the receiving side of the application.\n");
                printf("-c starts the sending side of the application.\n");
                printf("-p PORT specifies the UDP port number.\n");
                printf("-a ADDRESS in server mode specifies the local bind address. If omitted, the server listens on all suitable local addresses.\n");
                printf("-a HOST in client mode specifies the destination hostname or IPv4/IPv6 address. If a hostname resolves to multiple addresses, the implementation MUST attempt at least one of them.\n");
                printf("-i INPUT specifies the input file to send. If omitted or if INPUT is -, the client reads from stdin.\n");
                printf("-o OUTPUT specifies the output file to create or overwrite. If omitted or if OUTPUT is -, the server writes the received data to stdout.\n");
                printf("-w TIMEOUT specifies a positive timeout in whole seconds. If omitted, the value 1 is used.\n");
                exit(0);
            }
            default:
            {
                return -1;
            }
        }
    }
    if(config->is_client==1)
    {
        if(config->add_host[0]!='\0' && config->port!=0)
        {
            return 0;
        }
    }
    if(config->is_server==1)
    {
        if(config->port!=0)
        {
            return 0;
        }
    }
    return -1;
}