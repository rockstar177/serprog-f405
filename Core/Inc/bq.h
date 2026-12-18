#pragma once
#include <stdint.h>

/* ENE/TI bq8055a smart-battery gauge helpers (serprog-f405, stage 7).
   8-bit SMBus address of the pack gauge (7-bit 0x0B << 1). */
#define BQ_ADDR   0x16

/* SMBus PEC: CRC-8, poly 0x07, init 0x00, MSB-first, over every byte
   on the wire (address byte included). */
uint8_t bq_crc8(const uint8_t *p, int n);

/* Register-level SMBus write-word to the gauge, in the style of edi.c.
   wire = [BQ_ADDR|W] cmd lo hi [pec].  with_pec != 0 appends the PEC byte.
   Returns 0 on success, negative on error (same scheme as i2c.c). */
int bq_write_word(uint8_t cmd, uint16_t val, int with_pec);

/* Read a word register via the existing i2c helper (no PEC on reads here). */
int bq_read_word(uint8_t cmd, uint16_t *out);

/* Unseal a bq8030/8055-family gauge: write the two key words to
   ManufacturerAccess (0x00), back to back. The 4-byte unseal key is sent
   as two little-endian words (key_a first). Returns 0 if both writes ACKed. */
int bq_unseal(uint16_t key_a, uint16_t key_b, int with_pec);
int bq_write_block32(uint8_t cmd, const uint8_t *data, int with_pec);