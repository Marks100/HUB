/*! \file
*               Author: mstewart
*   \brief      HUB's watchdog supervision: the SE table (see WDGM_config.h)
*/
/***************************************************************************************************
**                              Includes                                                          **
***************************************************************************************************/
#include "WDGM_config.h"
#include "WDG.h"
#include "SCHED_config.h"

/***************************************************************************************************
**                              Defines                                                           **
***************************************************************************************************/
/* The checkpoints an SE reports in a cycle when its row runs on time: the cycle over the row's period */
#define HUB_SE_RUNS_2MS                 ( WDGM_HUB_CYCLE_MS / SCHED_PERIOD_2MS )
#define HUB_SE_RUNS_10MS                ( WDGM_HUB_CYCLE_MS / SCHED_PERIOD_10MS )
#define HUB_SE_RUNS_20MS                ( WDGM_HUB_CYCLE_MS / SCHED_PERIOD_20MS )

/* The window around that: a fifth either way and one more. Wide on purpose, so a tick the SysTick handler
   missed (a long callout, an interrupt held off) is not an expiry: it has to go on for more than HUB_SE_FAILED_TOLERANCE cycles in a row */
#define HUB_SE_MARGIN( runs )           ( ( ( runs ) / 5u ) + 1u )
#define HUB_SE_MIN( runs )              ( ( runs ) - HUB_SE_MARGIN( runs ) )
#define HUB_SE_MAX( runs )              ( ( runs ) + HUB_SE_MARGIN( runs ) )

#define HUB_SE_FAILED_TOLERANCE         ( 3u )      /* cycles out of the window in a row before an SE expires */
#define HUB_SE_GRACE_CYCLES             ( 10u )     /* the first second after the scheduler starts is not judged */

/***************************************************************************************************
**                              Data declarations and definitions                                 **
***************************************************************************************************/
STATIC const WDGM_se_cfg_st wdgm_hub_se_table_s[HUB_SE_COUNT] =
{
    [HUB_SE_CANIF]   = { HUB_SE_MIN( HUB_SE_RUNS_2MS ),  HUB_SE_MAX( HUB_SE_RUNS_2MS ),  HUB_SE_FAILED_TOLERANCE },
    [HUB_SE_DIAG_GW] = { HUB_SE_MIN( HUB_SE_RUNS_2MS ),  HUB_SE_MAX( HUB_SE_RUNS_2MS ),  HUB_SE_FAILED_TOLERANCE },
    [HUB_SE_UDS]     = { HUB_SE_MIN( HUB_SE_RUNS_10MS ), HUB_SE_MAX( HUB_SE_RUNS_10MS ), HUB_SE_FAILED_TOLERANCE },
    [HUB_SE_ERX_MGR] = { HUB_SE_MIN( HUB_SE_RUNS_20MS ), HUB_SE_MAX( HUB_SE_RUNS_20MS ), HUB_SE_FAILED_TOLERANCE }
};

/* An expiry is not recorded anywhere yet (expired_func_p is NULL_P): the watchdog resets the part, and WDGM_get_expired_se() is only readable
   from a debugger before that. Where it is to be kept (the shared RAM, the NVM) is to be decided: the shared RAM is BM, FBL and APP's fixed layout */
const WDGM_cfg_st wdgm_hub_cfg_s =
{
    .se_table       = wdgm_hub_se_table_s,
    .num_se         = (u8_t)HUB_SE_COUNT,
    .grace_cycles   = HUB_SE_GRACE_CYCLES,
    .set_trigger_condition_func_p = WDG_set_trigger_condition,
    .trigger_condition_ms         = WDGM_HUB_TRIGGER_CONDITION_MS,
    .expired_func_p               = NULL_P
};

/***************************************************************************************************
**                              Public Functions                                                  **
***************************************************************************************************/
/*!
****************************************************************************************************
*
*   \brief         The GPT callback: TIM2's period has gone by, so the watchdog is kicked if WDGM has granted credit for it
*
*   \author        MS
*
*   \return        none
*
*   \note          Called from the TIM2 interrupt, registered with HAL_TIM2_register_callback() in main.c
*
***************************************************************************************************/
void wdgm_hub_gpt_callback( void )
{
    WDG_trigger_tick( WDGM_HUB_GPT_PERIOD_MS );
}

/****************************** END OF FILE *******************************************************/