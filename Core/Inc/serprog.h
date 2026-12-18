#pragma once
#include <stdbool.h>
#define S_ACK			0x06
#define S_NAK			0x15

#define S_CMD_NOP           0x00	/* No operation					*/
#define S_CMD_Q_IFACE		0x01	/* Query interface version			*/
#define S_CMD_Q_CMDMAP		0x02	/* Query supported commands bitmap		*/
#define S_CMD_Q_PGMNAME		0x03	/* Query programmer name			*/
#define S_CMD_Q_SERBUF		0x04	/* Query Serial Buffer Size			*/
#define S_CMD_Q_BUSTYPE		0x05	/* Query supported bustypes			*/

#define S_CMD_SYNCNOP		0x10	/* Special no-operation that returns NAK+ACK	*/
#define S_CMD_Q_RDNMAXLEN	0x11	/* Query read-n maximum length			*/
#define S_CMD_S_BUSTYPE		0x12	/* Set used bustype(s).				*/
#define S_CMD_O_SPIOP		0x13	/* Perform SPI operation.			*/
#define S_CMD_S_SPI_FREQ	0x14	/* Set SPI clock frequency			*/
#define S_CMD_S_PIN_STATE	0x15	/* Enable/disable output drivers		*/
#define BUS_PARALLEL        0x01
#define BUS_LPC             0x02
#define BUS_FWH             0x04
#define BUS_SPI             0x08
#define S_CMD_X_EDI_ID      0x80
#define S_CMD_X_SMB_RD      0x81
#define S_CMD_X_SMB_BLK     0x82
#define S_CMD_X_SMB_WR      0x83
#define S_CMD_X_SMB_WB      0x85
#define S_CMD_X_SMB_UNSEAL  0x86
#define S_CMD_X_SMB_WBLK    0x87

void serprog_poll(void);
bool serprog_active(void);