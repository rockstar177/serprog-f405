#include "serprog.h"
#include "ringbuf.h"

extern ringbuf_t rx_rb, tx_rb;

void serprog_poll(void)
{
    static uint8_t cmd;        // saved command
    static bool    have_cmd;   // is exist ?
    if(RB_SIZE - rb_count(&tx_rb) < 3)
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
                rb_put(&tx_rb, S_NAK);   // есть лишние биты
            else
                rb_put(&tx_rb, S_ACK);   // только SPI
        }
        break;
        default:
            rb_put(&tx_rb, S_NAK);
        break;
    }
    have_cmd = false;
}