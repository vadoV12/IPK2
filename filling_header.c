#include "filling_header.h"
#include "checksum.h"
#include <stdio.h>
#include <string.h>
/**
 * @brief Fill the socketHeader structure.
 * @param socketHeader Pointer to the header structure to be filled.
 * @param data         Source buffer containing the data to be sent.
 * @param seq          Sequence number for packet ordering and tracking.
 * @param type         Packet type identifier.
 * @param size         Actual number of bytes to copy from the data buffer.
 * @param id           Unique session/connection identifier.
 */
void fillingHeader(struct socketHeader *socketHeader,char *data,uint32_t seq,uint16_t type,uint16_t size,uint32_t id)
{
    socketHeader->id=id;
    socketHeader->checksum=0;
    socketHeader->seq=seq;
    socketHeader->type=type;
    socketHeader->data_size=size;
    memset(socketHeader->data,0,sizeof(socketHeader->data));
    if(data!=NULL && size>0) 
    {
        memcpy(socketHeader->data,data,size);
    }
    socketHeader->checksum=checksum(socketHeader,sizeof(struct socketHeader));
}