/*! \file
*               Author: mstewart
*   \brief      HUB's watchdog supervision: which tasks are supervised, and how often each must run
*
*   \details    WDGM (xCOMMON) kicks the watchdog only while every supervised entity (SE) below reports its checkpoint as often as expected.
*               The SEs are the schedule rows that matter, each reporting in its wrapper in SCHED_config.c; WDGM_tick() is the last row.
*/
#ifndef WDGM_CONFIG_H
#define WDGM_CONFIG_H

/***************************************************************************************************
**                              Includes                                                          **
***************************************************************************************************/
#include "WDGM.h"

/***************************************************************************************************
**                              Defines                                                           **
***************************************************************************************************/
/* The supervision cycle: the period of the WDGM_tick() row. The hardware watchdog (wdg_cfg_s) must time out well after
   (WDGM_HUB_FAILED_TOLERANCE + 1) cycles */
#define WDGM_HUB_CYCLE_MS               ( 100u )

/***************************************************************************************************
**                              Data Types and Enums                                              **
***************************************************************************************************/
/* The id of an SE is its place in the table of WDGM_config.c */
typedef enum
{
    HUB_SE_CANIF = 0u,      /* CANIF_tick: the CAN receive and transmit queues */
    HUB_SE_DIAG_GW,         /* DIAG_GW_tick: the tester's gateway to the ERXs */
    HUB_SE_UDS,             /* UDS_tick: the hub's own diagnostic server */
    HUB_SE_ERX_MGR,         /* ERX_MGR_tick: the ERX ports and heartbeats */
    HUB_SE_COUNT
} hub_se_et;

/***************************************************************************************************
**                              Exported Globals                                                  **
***************************************************************************************************/
extern const WDGM_cfg_st wdgm_hub_cfg_s;

#endif /* WDGM_CONFIG_H multiple inclusion guard */

/****************************** END OF FILE *******************************************************/