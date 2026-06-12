/**
 * @file checksum.c
 * @brief Implementation of the Internet Checksum algorithm
 * @authors Andrej Vadovsky (xvadova00)
 * @note Based on the algorithm defined in RFC 1071
 */
#include "checksum.h"

/**
 * @brief Calculates the 16-bit one's complement sum of a data buffer
 * @param b Pointer to the data buffer
 * @param len Length of the data in bytes
 * @return 16-bit checksum in network byte order
*/
uint16_t checksum(void *b,int len)
{
    uint16_t *buf=b;
    uint32_t sum=0;

    /* Sum 16-bit words */
    while(len>1)
    {
        sum+=*buf++;
        len=len-2;
    }

    /* If the length is odd, add the last byte */
    if(len==1)
    {
        sum+=*(uint8_t *)buf;
    }

    /* Fold 32-bit sum to 16 bits: add carry bits to the lower 16 bits */
    sum=(sum>>16)+(sum&0xffff);
    /* Add any carry generated from the previous addition */
    sum+=(sum>>16);

    /* Return the one's complement of the final sum */
    return ~sum;
}