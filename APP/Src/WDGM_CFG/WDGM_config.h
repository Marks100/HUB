/*! \file
*               Author: mstewart
*   \brief      HUB's watchdog supervision: which tasks are supervised, and how often each must run
*
*   \details    WDGM (xCOMMON) grants the watchdog's trigger condition (a credit) only while every supervised entity (SE) below reports its checkpoint as often as expected.
*               The SEs are the schedule rows that matter, each reporting in its wrapper in SCHED_config.c; WDGM_tick() is the last row.
*               The hardware watchdog (the STM32 IWDG, WDG_HW_STM32) is a device of WDGM, with its own driver, configuration and credit: its driver kicks it
*               from TIM2, a periodic timer (HAL_TIM2_start_periodic_ms(): the GPT), which the driver starts and which spends the credit. The kicks come at
*               the timer's rate and stop when the credit runs out. This file is everything the project knows about it: its driver, its configuration,
*               and how its timer is started. A second watchdog (an SBC's) is one more device.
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
/* The supervision cycle: the period of the WDGM_tick() row. The hardware watchdog (WDGM_HUB_WDG_TIMEOUT_MS) must time out well after
   the credit has run out */
#define WDGM_HUB_CYCLE_MS               ( 100u )

/* The GPT: the timer interrupt that kicks the hardware while there is credit. Its period is the rate the watchdog is kicked at */
#define WDGM_HUB_GPT_PERIOD_MS          ( 10u )

/* The hardware watchdog's timeout: a kick must come within it. The first credit is granted by the first WDGM_tick() after the scheduler starts */
#define WDGM_HUB_WDG_TIMEOUT_MS         ( 5000u )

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

#endif /* WDGM_CONFIG_H multiple inclusion guard */

/****************************** END OF FILE *******************************************************/