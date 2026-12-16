#include "edi.h"
#include "spi_port.h"
#include <stdio.h>

int edi_read(uint32_t addr)
{
    uint32_t output = 0;
    spi_cs(true);
        spi_xfer(0x30);
    for (int i = 0; i < 3; ++i)
        spi_xfer((addr >> (16-8*i)) & 0xff);
    for (int i = 0; i < 8; ++i)
    {
        uint8_t buffer = spi_xfer(0xff);
        if(buffer == 0x5f)
            continue;
        else if (buffer == 0x50)
        {
            output = spi_xfer(0xff);
            spi_cs(false);
            return output;
        }
        else
        {
            printf("\t\tError!\r\n");
            spi_cs(false);
            return -1;
        }
    }
    spi_cs(false);
    return -1;
}