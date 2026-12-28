/*! \file
*               Author: mstewart
*   \brief      NRF24 config module
*/
/***************************************************************************************************
**                              Includes                                                          **
***************************************************************************************************/
#include "NRF24_config.h"
#include "NRF24.h"

/***************************************************************************************************
**                              Data declarations and definitions                                 **
***************************************************************************************************/
const NRF24_reg_config_st NRF24_default_tx_config_c[] = 
{
    { NRF24_REG_CONFIG,       1u, { 0x3E } },
	//{ NRF24_REG_EN_AUTO_ACK,  1u, { 0x3F } },
	{ NRF24_REG_EN_AUTO_ACK,  1u, { 0x00 } },
	{ NRF24_REG_EN_RXADDR,    1u, { 0x03 } },
    { NRF24_REG_SETUP_AW,     1u, { 0x03 } },
	{ NRF24_REG_SETUP_RETR,   1u, { 0xD3 } },
	{ NRF24_REG_RF_CH,        1u, { 0x4B } },
	{ NRF24_REG_RF_SETUP,     1u, { 0x26 } },
	{ NRF24_REG_RX_ADDR_P0,   5u, { 0xE7, 0xE7, 0xE7, 0xE7, 0xE7 } },
	{ NRF24_REG_RX_ADDR_P1,   5u, { 0xC2, 0xC2, 0xC2, 0xC2, 0xC2 } },
	{ NRF24_REG_RX_ADDR_P2,   1u, { 0xC3 } },
	{ NRF24_REG_RX_ADDR_P3,   1u, { 0xC4 } },
	{ NRF24_REG_RX_ADDR_P4,   1u, { 0xC5 } },
	{ NRF24_REG_RX_ADDR_P5,   1u, { 0xC6 } },
	{ NRF24_REG_TX_ADDR,      5u, { 0xE7, 0xE7, 0xE7, 0xE7, 0xE7 } },
	{ NRF24_REG_RX_PW_P0,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P1,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P2,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P3,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P4,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P5,     1u, { 0x00 } },
	{ NRF24_REG_DYNPD,        1u, { 0x01 } },
	{ NRF24_REG_FEATURE,      1u, { 0x07 } },
};

const NRF24_reg_config_st NRF24_HUB_config_c[] =
{
    { NRF24_REG_CONFIG,       1u, { 0x3F } },
	{ NRF24_REG_EN_AUTO_ACK,  1u, { 0x01 } },
	{ NRF24_REG_EN_RXADDR,    1u, { 0x01 } },
    { NRF24_REG_SETUP_AW,     1u, { 0x01 } },
	{ NRF24_REG_SETUP_RETR,   1u, { 0xF6 } },
	{ NRF24_REG_RF_CH,        1u, { 0x78 } },
	{ NRF24_REG_RF_SETUP,     1u, { 0x26 } }, /* 250 kbps, 0 dBm — matches SST node */
	{ NRF24_REG_RX_ADDR_P0,   5u, { 0xE7, 0xE7, 0xE7, 0xE7, 0xE7 } },
	{ NRF24_REG_RX_ADDR_P1,   5u, { 0xC2, 0xC2, 0xC2, 0xC2, 0xC2 } },
	{ NRF24_REG_RX_ADDR_P2,   1u, { 0xC3 } },
	{ NRF24_REG_RX_ADDR_P3,   1u, { 0xC4 } },
	{ NRF24_REG_RX_ADDR_P4,   1u, { 0xC5 } },
	{ NRF24_REG_RX_ADDR_P5,   1u, { 0xC6 } },
	{ NRF24_REG_TX_ADDR,      5u, { 0xE7, 0xE7, 0xE7, 0xE7, 0xE7 } },
	{ NRF24_REG_RX_PW_P0,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P1,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P2,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P3,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P4,     1u, { 0x00 } },
	{ NRF24_REG_RX_PW_P5,     1u, { 0x00 } },
	{ NRF24_REG_DYNPD,        1u, { 0x01 } },
	{ NRF24_REG_FEATURE,      1u, { 0x06 } },
};

const NRF24_config_table_st NRF24_config_table_c[] = 
{
    { NRF24_default_tx_config_c, 22u },
    { NRF24_HUB_config_c,        22u },
};

/***************************************************************************************************
**                              Private Functions                                                 **
***************************************************************************************************/
/* None */

/****************************** END OF FILE *******************************************************/
