#ifndef FILLING_HEADER_H
#define FILLING_HEADER_H

#include "config.h"

void fillingHeader(struct socketHeader *socketHeader,char *data,uint32_t seq,uint16_t type,uint16_t size,uint32_t id);

#endif
