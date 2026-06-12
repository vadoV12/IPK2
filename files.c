#include <stdio.h>
#include "files.h"
#include <string.h>
FILE *openFILE(struct config *config)
{
    if(strcmp("-",config->out_in)==0 || config->out_in[0] == '\0')
    {
        if(config->is_client)
        {
            return stdin;
        }
        if(config->is_server)
        {
            return stdout;
        }
    }
    if(config->is_client)
    {
            FILE *F=fopen(config->out_in,"rb");
            if(F==NULL)
            {
                return NULL;
            }
            return F;
    }
    if(config->is_server)
    {
        FILE *F=fopen(config->out_in,"wb");
        if(F==NULL)
        {
            return NULL;
        }
        return F;
    }

    return NULL;
}