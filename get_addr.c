/**
 * @file get_addr.c
 * @brief hostname resolution utilities
 * @author Andrej Vadovsky (xvadova00)
 */
#include "get_addr.h"
#include <sys/socket.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/**
 * @brief Resolves target hostname or IP string to addrinfo structures
 * @param config Scanner configuration containing the target host
 * @return STATUS_OK on success, STATUS_ERROR if resolution fails
*/
Status GetAddrForDomain(struct config *config)
{
    struct addrinfo hints;
    struct addrinfo *server_info;
    memset(&hints,0,sizeof(hints));
    
    /* Allow both IPv4 and IPv6 */
    hints.ai_family=AF_UNSPEC;
    hints.ai_socktype=SOCK_DGRAM;
    hints.ai_protocol=0;
    char *host_ptr=NULL;
    if(config->add_host[0]!='\0') 
    {
        host_ptr=config->add_host;
    }
    if(config->is_server==1)
    {
        hints.ai_flags=AI_PASSIVE;
    }

    char port_str[6];
    snprintf(port_str,sizeof(port_str),"%d",config->port);

    /* Perform DNS resolution or IP string parsing */
    int status=getaddrinfo(host_ptr,port_str,&hints,&server_info);
    if(status!=0||server_info==NULL||server_info->ai_addr==NULL)
    {
        return STATUS_ERROR;
    }
    
    /* Store the linked list of resolved addresses in config */
    config->server_info=server_info;
    return STATUS_OK;
}
