/*! \file
*               Author: mstewart
*   \brief      HUB's watchdog supervision: which tasks are supervised, and how often each must run
*
*   \details    WDGM (xCOMMON) grants the watchdog's trigger condition (a credit) only while every supervised entity (SE) below reports its checkpoint as often as expected.
*               The SEs are the schedule rows that matter, each reporting in its wrapper in SCHED_config.c; WDGM_tick() is the last row.
*               The hardware watchdog is kicked from TIM2, a periodic timer (HAL_TIM2_start_periodic_ms(): the GPT), by WDG_trigger_tick(), which spends the credit:
*               the kicks come at the timer's rate and stop when the credit runs out.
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

/* The GPT: the timer interrupt that kicks the hardware while there is credit. Its period is the rate the watchdog is kicked at */
#define WDGM_HUB_GPT_PERIOD_MS          ( 10u )

/* The credit WDGM grants on each healthy cycle: it must outlast the next cycle and a timer period, so it never runs out between two good cycles.
   It is also how long the kicks go on after the last good cycle (the watchdog's own timeout is on top of that) */
#define WDGM_HUB_TRIGGER_CONDITION_MS   ( 250u )
_Static_assert( WDGM_HUB_TRIGGER_CONDITION_MS > ( WDGM_HUB_CYCLE_MS + WDGM_HUB_GPT_PERIOD_MS ), "the credit must outlast a cycle and a timer period" );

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

void wdgm_hub_gpt_callback( void );

#endif /* WDGM_CONFIG_H multiple inclusion guard */

/****************************** END OF FILE *******************************************************/