#include "bq.h"
#include "i2c.h"              /* hi2c1, smbus_read_word */

/* ---- SMBus PEC (CRC-8, poly 0x07, init 0x00, MSB-first) ---- */
uint8_t bq_crc8(const uint8_t *p, int n)
{
    uint8_t crc = 0;
    for (int i = 0; i < n; i++) {
        crc ^= p[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07)
                               : (uint8_t)(crc << 1);
    }
    return crc;
}

/* ---- write-word with optional PEC, register-level (edi.c style) ----
   Error codes mirror i2c.c: -1 busy, -2 SB, -3 addr NACK, -4 addr TO,
   -(5+i) NACK on frame byte i, -20 TXE TO, -21 last-byte NACK, -22 BTF TO. */
int bq_write_word(uint8_t cmd, uint16_t val, int with_pec)
{
    I2C_TypeDef *I2Cx = hi2c1.Instance;
    uint32_t t;
    uint8_t frame[4];
    int n = 0;

    frame[n++] = cmd;
    frame[n++] = (uint8_t)(val & 0xff);
    frame[n++] = (uint8_t)(val >> 8);
    if (with_pec) {
        /* PEC covers the write address and every data byte on the wire. */
        uint8_t pbuf[4] = { (uint8_t)(BQ_ADDR & ~1u), frame[0], frame[1], frame[2] };
        frame[n++] = bq_crc8(pbuf, 4);
    }

    t = 100000; while (I2Cx->SR2 & I2C_SR2_BUSY) if (!--t) return -1;
    I2Cx->CR1 &= ~I2C_CR1_POS;

    I2Cx->CR1 |= I2C_CR1_START;
    t = 100000; while (!(I2Cx->SR1 & I2C_SR1_SB)) if (!--t) return -2;
    I2Cx->DR = BQ_ADDR & ~1u;
    t = 100000;
    while (!(I2Cx->SR1 & I2C_SR1_ADDR)) {
        if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -3; }
        if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -4; }
    }
    (void)I2Cx->SR1; (void)I2Cx->SR2;                 /* clear ADDR */

    for (int i = 0; i < n; i++) {
        t = 100000;
        while (!(I2Cx->SR1 & I2C_SR1_TXE)) {
            if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -(5 + i); }
            if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -20; }
        }
        I2Cx->DR = frame[i];
    }
    t = 100000;
    while (!(I2Cx->SR1 & I2C_SR1_BTF)) {
        if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -21; }
        if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -22; }
    }
    I2Cx->CR1 |= I2C_CR1_STOP;
    t = 100000; while (I2Cx->CR1 & I2C_CR1_STOP) if (!--t) break;
    return 0;
}

/* ---- read a word (no PEC) via the existing i2c helper ---- */
int bq_read_word(uint8_t cmd, uint16_t *out)
{
    uint8_t buf[2] = {0};
    int st = smbus_read_word(BQ_ADDR, cmd, buf);   /* 0=OK,1=ERR,2=BUSY,3=TIMEOUT */
    if (st == 0 && out) *out = (uint16_t)(buf[0] | (buf[1] << 8));
    return st;
}

/* ---- unseal: two key words into ManufacturerAccess (0x00) ---- */
int bq_unseal(uint16_t key_a, uint16_t key_b, int with_pec)
{
    int st = bq_write_word(0x00, key_a, with_pec);
    if (st < 0) return st;
    return bq_write_word(0x00, key_b, with_pec);
}
int bq_write_block32(uint8_t cmd, const uint8_t *data, int with_pec)  /* fixed 32-byte block */
{
    I2C_TypeDef *I2Cx = hi2c1.Instance; uint32_t t;
    uint8_t f[40]; int m=0;
    f[m++]=cmd; f[m++]=32;                 /* SMBus block count */
    for (int i=0;i<32;i++) f[m++]=data[i];
    if (with_pec)
    {
        uint8_t pb[40];
        int k=0;
        pb[k++]=BQ_ADDR&~1u;
        for(int i=0;i<m;i++) pb[k++]=f[i];
        f[m++]=bq_crc8(pb,k);
    }
    t=100000; while(I2Cx->SR2&I2C_SR2_BUSY) if(!--t) return -1;
    I2Cx->CR1&=~I2C_CR1_POS; I2Cx->CR1|=I2C_CR1_START;
    t=100000; while(!(I2Cx->SR1&I2C_SR1_SB)) if(!--t) return -2;
    I2Cx->DR=BQ_ADDR&~1u;
    t=100000; while(!(I2Cx->SR1&I2C_SR1_ADDR)){ if(I2Cx->SR1&I2C_SR1_AF){I2Cx->SR1&=~I2C_SR1_AF;I2Cx->CR1|=I2C_CR1_STOP;return -3;} if(!--t){I2Cx->CR1|=I2C_CR1_STOP;return -4;} }
    (void)I2Cx->SR1;(void)I2Cx->SR2;
    for(int i=0;i<m;i++){ t=100000; while(!(I2Cx->SR1&I2C_SR1_TXE)){ if(I2Cx->SR1&I2C_SR1_AF){I2Cx->SR1&=~I2C_SR1_AF;I2Cx->CR1|=I2C_CR1_STOP;return -(5+i>127?127:5+i);} if(!--t){I2Cx->CR1|=I2C_CR1_STOP;return -20;} } I2Cx->DR=f[i]; }
    t=100000; while(!(I2Cx->SR1&I2C_SR1_BTF)){ if(I2Cx->SR1&I2C_SR1_AF){I2Cx->SR1&=~I2C_SR1_AF;I2Cx->CR1|=I2C_CR1_STOP;return -21;} if(!--t){I2Cx->CR1|=I2C_CR1_STOP;return -22;} }
    I2Cx->CR1|=I2C_CR1_STOP; t=100000; while(I2Cx->CR1&I2C_CR1_STOP) if(!--t) break;
    return 0;
}