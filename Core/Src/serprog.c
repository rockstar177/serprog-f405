#include "serprog.h"
#include "ringbuf.h"
#include "spi_port.h"
//#include "spi.h"
#include <stdio.h>
extern ringbuf_t rx_rb, tx_rb;

void serprog_poll(void)
{
    static uint8_t cmd;        // saved command
    static bool    have_cmd;   // is exist ?
    if(RB_SIZE - rb_count(&tx_rb) < 33)
        return;
    if(!have_cmd)
    {
        if(!rb_get(&rx_rb, &cmd)) //is empty;
            return;
        have_cmd = true;
    }
    if (cmd == S_CMD_O_SPIOP && rb_count(&rx_rb) < 6) return;
    if (rb_count(&rx_rb) < 1 && cmd == S_CMD_S_BUSTYPE)
        return;
    switch (cmd)
    {
        case S_CMD_NOP:
            rb_put(&tx_rb, S_ACK);
        break;
        case S_CMD_SYNCNOP:
            rb_put(&tx_rb, S_NAK);
            rb_put(&tx_rb, S_ACK);
        break;
        case S_CMD_Q_IFACE:
        {
            rb_put(&tx_rb, S_ACK);
            rb_put(&tx_rb, 0x01);
            rb_put(&tx_rb, 0x00);
        }
        break;
        case S_CMD_Q_SERBUF:
        {
            rb_put(&tx_rb, S_ACK);
            rb_put(&tx_rb, 0xff);
            rb_put(&tx_rb, 0xff);
        }
        break;
        case S_CMD_Q_BUSTYPE:
        {
            rb_put(&tx_rb, S_ACK);
            rb_put(&tx_rb, 0x08);
        }
        break;
        case S_CMD_S_BUSTYPE:
        {
            uint8_t bus;
            rb_get(&rx_rb, &bus);
            if (bus & ~BUS_SPI)
                rb_put(&tx_rb, S_NAK);
            else
                rb_put(&tx_rb, S_ACK);   // only SPI
        }
        break;
        case S_CMD_Q_PGMNAME:
        {
            rb_put(&tx_rb, S_ACK);
            static const char name[16] = "serprog-f405";
            for (int i = 0; i < 16; i++)
                rb_put(&tx_rb,name[i]);
        }
        break;
        case S_CMD_Q_CMDMAP:
        {
            uint8_t map[32]={0};
            rb_put(&tx_rb, S_ACK);
            static const uint8_t cmds[] = { S_CMD_NOP, S_CMD_O_SPIOP, S_CMD_Q_SERBUF, S_CMD_Q_CMDMAP, S_CMD_Q_IFACE, S_CMD_SYNCNOP, S_CMD_Q_PGMNAME, S_CMD_S_BUSTYPE, S_CMD_Q_BUSTYPE };
            for (int j = 0; j < sizeof(cmds); ++j)
            {
                uint8_t c = cmds[j];
                map[c >> 3] |= 1 << (c & 7);
            }
            for (int i = 0; i < 32; ++i)
                rb_put(&tx_rb, map[i]);
        }
        break;
        case S_CMD_O_SPIOP:
        {
            uint8_t slen[3] = {0}, rlen[3] = {0};
            for (int i = 0; i < 3; ++i)
                rb_get(&rx_rb, &slen[i]);
            for (int i = 0; i < 3; ++i)
                rb_get(&rx_rb, &rlen[i]);
            uint32_t slen_v = slen[0] | (slen[1] << 8) | (slen[2] << 16);
            uint32_t rlen_v = rlen[0] | (rlen[1] << 8) | (rlen[2] << 16);
            printf("slen=%lu rlen=%lu\r\n", (unsigned long) slen_v, (unsigned long)rlen_v);
            rb_put(&tx_rb, S_ACK);
            spi_cs(true);
            for (uint32_t i = 0; i < slen_v; ++i)
            {
                uint8_t res = 0;
                rb_get(&rx_rb,&res);
                spi_xfer(res);
            }
            for (uint32_t i = 0; i < rlen_v; ++i)
                rb_put(&tx_rb,spi_xfer(0xff));
            spi_cs(false);
        }
        break;
        default:
            rb_put(&tx_rb, S_NAK);
        break;
    }
    have_cmd = false;
}