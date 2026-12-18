#include "serprog.h"
#include "ringbuf.h"
#include "spi_port.h"
#include "edi.h"
#include "i2c.h"
#include "bq.h"

extern ringbuf_t rx_rb, tx_rb;
static bool busy;
bool serprog_active(void)
{
    return busy;
}
void serprog_poll(void)
{
    static uint8_t cmd;        // saved command
    static bool    have_cmd;   // is exist ?
    static uint32_t left_s = 0;
    static uint32_t left_r = 0;
    if (busy)
    {
        uint8_t b;
        while (left_s > 0 && rb_get(&rx_rb, &b))
        {
            spi_xfer(b);
            left_s--;
        }
        if (left_s == 0)
        {
            while (left_r > 0 && rb_count(&tx_rb) < RB_SIZE)
            {
                rb_put(&tx_rb, spi_xfer(0xff));
                left_r--;
            }
        }
        if (left_s == 0 && left_r == 0)
        {
            spi_cs(false);
            busy = false;
        }
        return;
    }
    if(RB_SIZE - rb_count(&tx_rb) < 40)
        return;
    if(!have_cmd)
    {
        if(!rb_get(&rx_rb, &cmd)) //is empty;
            return;
        have_cmd = true;
    }
    if (cmd == S_CMD_O_SPIOP && rb_count(&rx_rb) < 6) return;
    if (cmd == S_CMD_S_SPI_FREQ && rb_count(&rx_rb) < 4) return;
    if (cmd == S_CMD_S_PIN_STATE && rb_count(&rx_rb) < 1) return;
    if ((cmd == S_CMD_X_SMB_RD || cmd == S_CMD_X_SMB_BLK) && rb_count(&rx_rb) < 2) return;
    if (cmd == S_CMD_X_SMB_WB && rb_count(&rx_rb) < 3) return;
    if (cmd == S_CMD_X_SMB_WR && rb_count(&rx_rb) < 4) return;
    if (cmd == S_CMD_S_BUSTYPE && rb_count(&rx_rb) < 1) return;
    if (cmd == S_CMD_X_SMB_UNSEAL && rb_count(&rx_rb) < 5) return;
    if (cmd == S_CMD_X_SMB_WBLK && rb_count(&rx_rb) < 34) return;
    switch (cmd)
    {
        case S_CMD_NOP:
            rb_put(&tx_rb, S_ACK);
        break;
        case S_CMD_SYNCNOP:
            rb_put(&tx_rb, S_NAK);
            rb_put(&tx_rb, S_ACK);
        break;
        case S_CMD_X_SMB_UNSEAL:
        {
            uint8_t a_lo, a_hi, b_lo, b_hi, pec;
            rb_get(&rx_rb, &a_lo); rb_get(&rx_rb, &a_hi);
            rb_get(&rx_rb, &b_lo); rb_get(&rx_rb, &b_hi);
            rb_get(&rx_rb, &pec);
            int st = bq_unseal((uint16_t)(a_lo | (a_hi << 8)), (uint16_t)(b_lo | (b_hi << 8)), pec);
            if (st < 0) { HAL_I2C_DeInit(&hi2c1); HAL_I2C_Init(&hi2c1); }
            rb_put(&tx_rb, S_ACK);
            rb_put(&tx_rb, (uint8_t)st);
        }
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
        case S_CMD_X_SMB_WBLK:
        {
            uint8_t cmd, pec, data[32];
            rb_get(&rx_rb,&cmd);
            for(int i=0;i<32;i++)
                rb_get(&rx_rb,&data[i]);
            rb_get(&rx_rb,&pec);
            int st=bq_write_block32(cmd,data,pec);
            if(st<0)
            {
                HAL_I2C_DeInit(&hi2c1);
                HAL_I2C_Init(&hi2c1);
            }
            rb_put(&tx_rb,S_ACK); rb_put(&tx_rb,(uint8_t)st);
        }
        break;
        case S_CMD_Q_CMDMAP:
        {
            uint8_t map[32]={0};
            rb_put(&tx_rb, S_ACK);
            static const uint8_t cmds[] = { S_CMD_X_SMB_WBLK, S_CMD_X_SMB_UNSEAL, S_CMD_X_SMB_WB, S_CMD_X_SMB_WR, S_CMD_X_SMB_BLK, S_CMD_X_EDI_ID,S_CMD_X_SMB_RD, S_CMD_S_PIN_STATE, S_CMD_NOP, S_CMD_O_SPIOP,
            S_CMD_Q_SERBUF, S_CMD_Q_CMDMAP, S_CMD_Q_IFACE, S_CMD_S_SPI_FREQ, S_CMD_SYNCNOP, S_CMD_Q_PGMNAME, S_CMD_S_BUSTYPE, S_CMD_Q_BUSTYPE };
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
            rb_put(&tx_rb, S_ACK);
            spi_cs(true);
            left_s = slen_v;
            left_r = rlen_v;
            busy = true;
        }
        break;
        case S_CMD_S_SPI_FREQ:
        {
            uint8_t freq[4] = {0};
            for (int i = 0; i < 4; ++i)
                rb_get(&rx_rb, &freq[i]);
            uint32_t freq_v = freq[0] | (freq[1] << 8) | (freq[2] << 16) | ((uint32_t)freq[3] << 24);
            if(freq_v == 0)
                rb_put(&tx_rb, S_NAK);
            else
            {
                uint32_t real = spi_set_freq(freq_v);
                rb_put(&tx_rb, S_ACK);
                for (int i = 0; i < 4; ++i)
                    rb_put(&tx_rb, (real >> (8*i)) & 0xff);
            }
        }
        break;
        case S_CMD_S_PIN_STATE:
        {
            uint8_t buffer = 0;
            rb_get(&rx_rb, &buffer);
            if(buffer == 0)
            {
                spi_pins(false);
                rb_put(&tx_rb, S_ACK);
            }
            else if(buffer == 1)
            {
                spi_pins(true);
                rb_put(&tx_rb, S_ACK);
            }
            else
                rb_put(&tx_rb, S_NAK);
        }
        break;
        case S_CMD_X_EDI_ID:
        {
            uint8_t hw = 0, id = 0;
            int r = -1;
            spi_pins(true);
            for (int i = 0; i < 10; ++i)
            {
                r = edi_read(0xff00);
                if (r >= 0)
                    break;
            }
            if (r >= 0)
            {
                hw = r;
                r = -1;
                for (int i = 0; i < 10; ++i)
                {
                    r = edi_read(0xff24);
                    if (r >= 0)
                        break;
                }
                if (r >= 0)
                    id = r;
            }
            rb_put(&tx_rb, S_ACK);
            rb_put(&tx_rb, hw);
            rb_put(&tx_rb, id);
        }
        break;
        case S_CMD_X_SMB_RD:
        {
            uint8_t addr, cmd, buf[2] = {0};
            rb_get(&rx_rb, &addr);
            rb_get(&rx_rb, &cmd);
            int st = smbus_read_word(addr, cmd, buf);  // 0=OK,1=ERR,2=BUSY,3=TIMEOUT
            rb_put(&tx_rb, S_ACK);
            rb_put(&tx_rb, (uint8_t)st);
            rb_put(&tx_rb, buf[0]);
            rb_put(&tx_rb, buf[1]);
        }
        /*
            uint8_t addr, cmd, buf[2];
            rb_get(&rx_rb, &addr);
            rb_get(&rx_rb, &cmd);
            if (smbus_read_word(addr, cmd, buf) == HAL_OK)
            {
                rb_put(&tx_rb, S_ACK);
                rb_put(&tx_rb, buf[0]);
                rb_put(&tx_rb, buf[1]);
            }
            else
                rb_put(&tx_rb, S_NAK);
        }*/
        break;
        case S_CMD_X_SMB_WR:
        {
            uint8_t addr, cmd, lo, hi;
            rb_get(&rx_rb, &addr);
            rb_get(&rx_rb, &cmd);
            rb_get(&rx_rb, &lo);
            rb_get(&rx_rb, &hi);
            int st = smbus_write_word(addr, cmd, (uint16_t)(lo | (hi << 8)));
            if (st < 0) { HAL_I2C_DeInit(&hi2c1); HAL_I2C_Init(&hi2c1); }
            rb_put(&tx_rb, S_ACK);
            //rb_put(&tx_rb, (st == 0) ? 0x00 : 0xFF);
            rb_put(&tx_rb, (uint8_t)st);
        }
        break;
        case S_CMD_X_SMB_WB:
        {
            uint8_t addr, cmd, data;
            rb_get(&rx_rb, &addr);
            rb_get(&rx_rb, &cmd);
            rb_get(&rx_rb, &data);
            int st = smbus_write_byte(addr, cmd, data);
            if (st < 0) { HAL_I2C_DeInit(&hi2c1); HAL_I2C_Init(&hi2c1); }
            rb_put(&tx_rb, S_ACK);
            rb_put(&tx_rb, (uint8_t)st);
        }
        break;
        case S_CMD_X_SMB_BLK:
        {
            uint8_t addr, cmd, buf[32];
            rb_get(&rx_rb, &addr);
            rb_get(&rx_rb, &cmd);
            int n = smbus_read_block(addr, cmd, buf);
            if (n < 0) {
                HAL_I2C_DeInit(&hi2c1); HAL_I2C_Init(&hi2c1);   /* лечим залипший BUSY */
                rb_put(&tx_rb, S_ACK); rb_put(&tx_rb, 0xFF); rb_put(&tx_rb, 0);
            } else {
                rb_put(&tx_rb, S_ACK); rb_put(&tx_rb, 0x00); rb_put(&tx_rb, (uint8_t)n);
                for (int i = 0; i < n; i++) rb_put(&tx_rb, buf[i]);
            }
            break;
        }
        break;
        default:
            rb_put(&tx_rb, S_NAK);
        break;
    }
    have_cmd = false;
}