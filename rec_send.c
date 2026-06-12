#include "rec_send.h"
#include "checksum.h"
#include "filling_header.h"
#include <unistd.h>
#include <netinet/udp.h>
#include "config.h"
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include <errno.h>
/**
 * @brief Sends a file over UDP.
 * @param socketUDP UDP socket.
 * @param file      Pointer to the open file to be sent.
 * @param config    Configuration including timeouts.
 * @return 0 on successful transfer.
 */
int sendFILE(int socketUDP,FILE *file,struct config *config)
{
    ssize_t bytes=0;
    srand(time(NULL));
    uint32_t id=1024+rand()%64511;      //random number generated. Number was recommended by GEMINI.
    struct socketHeader socketHeader[500];
    int seq=0;
    struct socketHeader temp;
    memset(socketHeader,0,sizeof(socketHeader));
    memset(&temp,0,sizeof(temp));
    struct timespec progress_start,now;
    char buffer[1200];
    size_t bytesRead=0;
    fillingHeader(socketHeader,buffer,seq,0,(uint16_t)bytesRead,id);
    send(socketUDP,&socketHeader[0],sizeof(struct socketHeader)-sizeof(socketHeader[0].data)+socketHeader[0].data_size,0);
    clock_gettime(CLOCK_MONOTONIC,&progress_start);
    clock_gettime(CLOCK_MONOTONIC,&now);
    struct timeval tv;
    tv.tv_sec=0;
    tv.tv_usec=50000;  
    setsockopt(socketUDP,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
    //handshake
    while(true)
    {
        clock_gettime(CLOCK_MONOTONIC,&now);
        if(now.tv_sec-progress_start.tv_sec>=config->timeout)
        {
            fprintf(stderr,"No progress within limit\n");
            exit(1);
        }
        memset(&temp,0,sizeof(temp));
        bytes=recv(socketUDP,&temp,sizeof(temp),0);
        if(bytes>0)
        {
            if(temp.type==4 && temp.id==id)
            {
                break;  //Handskahe successful
            }
        }
        else
        {
            send(socketUDP,&socketHeader[0],sizeof(struct socketHeader)-sizeof(socketHeader[0].data)+socketHeader[0].data_size,0);
        }
    }
    //data
    int index=0;
    int seq_send=seq;
    int succesfull=0;   //Number of successful packets send
    while(true)
    {
        while(index<500 && (bytesRead=fread(buffer,1,1100,file))>0)
        {
            fillingHeader(&socketHeader[index],buffer,seq_send,1,(uint16_t)bytesRead,id);
            index++;
            seq_send=seq+index;
        }
        if(bytesRead==0 && succesfull==index)
        {
            break;
        }
        for(int i=0;i<index;i++)
        {
            send(socketUDP,&socketHeader[i],sizeof(struct socketHeader)-sizeof(socketHeader->data)+socketHeader[i].data_size,0);
        }
        clock_gettime(CLOCK_MONOTONIC,&progress_start);
        clock_gettime(CLOCK_MONOTONIC,&now);
        while(true)
        {
            clock_gettime(CLOCK_MONOTONIC,&now);
            if(now.tv_sec-progress_start.tv_sec>=config->timeout)
            {
                fprintf(stderr,"No progress within limit\n");
                exit(1);
            }
            memset(&temp,0,sizeof(temp));
            while(true)
            {
                bytes=recv(socketUDP,&temp,sizeof(temp),0);
                if(bytes>0)
                {
                    if(temp.type==3 && temp.id==id)
                    {
                        for(int i=succesfull;i<index;i++)
                        {
                            if(temp.ack==socketHeader[i].seq)
                            {
                                succesfull=i+1;
                                seq=socketHeader[i].seq+1;
                                clock_gettime(CLOCK_MONOTONIC,&progress_start);
                                break;
                            }
                        }
                    }
                }
                else
                {
                    break;
                }
            }
            if(succesfull==index)
            {
                break;
            }
            if(succesfull>0)
            {
                for(int i=0;i<index-succesfull;i++)
                {
                    socketHeader[i]=socketHeader[succesfull+i];
                }
                index=index-succesfull;
                seq_send=seq+index;
                succesfull=0;
                while(index<500 && (bytesRead=fread(buffer,1,1100,file))>0)
                {
                    fillingHeader(&socketHeader[index],buffer,seq_send,1,(uint16_t)bytesRead,id);
                    index++;
                    seq_send=seq+index;
                }
            }
            for(int i=0;i<index;i++)
            {
                send(socketUDP,&socketHeader[i],sizeof(struct socketHeader)-sizeof(socketHeader->data)+socketHeader[i].data_size,0);
            }
        }
    }
    //end
    fillingHeader(&socketHeader[0],buffer,seq,2,(uint16_t)bytesRead,id);
    int finalRetries=0;
    send(socketUDP,&socketHeader[0],sizeof(struct socketHeader)-sizeof(socketHeader[0].data)+socketHeader[0].data_size,0);
    while(true)
    {
        memset(&temp,0,sizeof(temp));
        bytes=recv(socketUDP,&temp,sizeof(struct socketHeader),0);
        if(bytes>0)
        {
            if(temp.type==3 && temp.ack==socketHeader[0].seq && temp.id==id)
            {
                clock_gettime(CLOCK_MONOTONIC,&progress_start);
                break;
            }
        }
        else
        {
            if(finalRetries>=10)
            {
                return 0;
            }
            finalRetries++;
            send(socketUDP,&socketHeader[0],sizeof(struct socketHeader)-sizeof(socketHeader[0].data)+socketHeader[0].data_size,0);
        }
    }
    return 0;
}

/**
 * @brief Receives a file over UDP.
 * @param socketUDP UDP socket.
 * @param file      Pointer to the open file where data will be saved.
 * @return 0 on successful reception.
 */
int recvFILE(int socketUDP,FILE *file)
{
    struct sockaddr_storage client_addr;
    socklen_t client_len = sizeof(client_addr);
    uint32_t seq=0;
    uint16_t type=1;
    ssize_t bytes=0;
    uint32_t id=0;
    struct socketHeader socketHeader;
    memset(&socketHeader,0,sizeof(socketHeader));
    while(true)
    {
        memset(&socketHeader,0,sizeof(socketHeader));
        bytes=recvfrom(socketUDP,&socketHeader,sizeof(struct socketHeader),0,(struct sockaddr*)&client_addr,&client_len);
        if(bytes<0) 
        {
            if(errno==EAGAIN || errno==EWOULDBLOCK) 
            {
                fprintf(stderr,"No progress within limit\n");
                exit(1); 
            }
        }
        if(bytes==0)
        {
            continue;
        }
        int checksum_new=checksum(&socketHeader,sizeof(struct socketHeader));
        if(checksum_new!=0)
        {
            continue;
        }
        if(socketHeader.type==0)
        {
            connect(socketUDP,(struct sockaddr*)&client_addr,client_len);
            id=socketHeader.id;
            socketHeader.type=4; 
            socketHeader.ack=socketHeader.seq; 
            socketHeader.data_size=0;    
            socketHeader.checksum=0;    
            socketHeader.checksum=checksum(&socketHeader,sizeof(struct socketHeader));
            send(socketUDP,&socketHeader,sizeof(struct socketHeader)-sizeof(socketHeader.data)+socketHeader.data_size,0);
            break;
        }
    }
    while(type==1)
    {
        memset(&socketHeader,0,sizeof(socketHeader));
        bytes=recv(socketUDP,&socketHeader,sizeof(struct socketHeader),0);
        if(bytes<0) 
        {
            if(errno==EAGAIN || errno==EWOULDBLOCK) 
            {
                fprintf(stderr,"No progress within limit\n");
                exit(1); 
            }
        }
        if(bytes==0)
        {
            continue;
        }
        int checksum_new=checksum(&socketHeader,sizeof(struct socketHeader));
        if(checksum_new!=0)
        {
            continue;
        }
        //FIN packet: close file and send final ACK
        if(socketHeader.type==2 && id==socketHeader.id)
        {
            fflush(file);
            socketHeader.type=3; 
            socketHeader.ack=socketHeader.seq; 
            socketHeader.checksum=0;    
            socketHeader.checksum=checksum(&socketHeader,sizeof(struct socketHeader));
            send(socketUDP,&socketHeader,sizeof(struct socketHeader)-sizeof(socketHeader.data)+socketHeader.data_size,0);
            break;
        }
        //Handshake packet
        if(socketHeader.type==0 && id==socketHeader.id)
        {
            socketHeader.type=4; 
            socketHeader.ack=socketHeader.seq; 
            socketHeader.data_size=0;    
            socketHeader.checksum=0;    
            socketHeader.checksum=checksum(&socketHeader,sizeof(struct socketHeader));
            send(socketUDP,&socketHeader,sizeof(struct socketHeader)-sizeof(socketHeader.data)+socketHeader.data_size,0);
            continue;
        }
        //Data packet
        if(socketHeader.seq==seq && id==socketHeader.id && socketHeader.type==1)
        {
            fwrite(socketHeader.data,1,socketHeader.data_size,file);
            fflush(file);
            socketHeader.type=3; 
            socketHeader.ack=socketHeader.seq;
            socketHeader.data_size=0;    
            socketHeader.checksum=0;    
            socketHeader.checksum=checksum(&socketHeader,sizeof(struct socketHeader));
            send(socketUDP,&socketHeader,sizeof(struct socketHeader)-sizeof(socketHeader.data)+socketHeader.data_size,0);
            seq++;
        }
        else if(id!=socketHeader.id)
        {
            continue;
        }
        //If id is alright but sequence is not, last accepted packet number is being sent
        else
        {
            if(seq>0)
            {
                socketHeader.type=3;
                socketHeader.ack=seq-1;
                socketHeader.data_size=0;
                socketHeader.checksum=0;
                socketHeader.checksum=checksum(&socketHeader,sizeof(struct socketHeader));
                send(socketUDP,&socketHeader,sizeof(struct socketHeader)-sizeof(socketHeader.data)+socketHeader.data_size,0);
            }
            continue;
        }
    }
    return 0;
}