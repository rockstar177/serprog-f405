#include "serprog.h"
#include "ringbuf.h"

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
            uint8_t zeros[32]={0};
            rb_put(&tx_rb, S_ACK);
            static const uint8_t cmds[] = { S_CMD_NOP, S_CMD_Q_SERBUF, S_CMD_Q_CMDMAP, S_CMD_Q_IFACE, S_CMD_SYNCNOP, S_CMD_Q_PGMNAME, S_CMD_S_BUSTYPE, S_CMD_Q_BUSTYPE };
            for (int j = 0; j < sizeof(cmds); ++j)
            {
                uint8_t c = cmds[j];
                zeros[c >> 3] |= 1 << (c & 7);
            }
            for (int i = 0; i < 32; ++i)
                rb_put(&tx_rb,zeros[i]);
        }
        break;
        default:
            rb_put(&tx_rb, S_NAK);
        break;
    }
    have_cmd = false;
}