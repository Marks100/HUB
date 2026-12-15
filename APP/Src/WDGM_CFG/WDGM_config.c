/*! \file
*               Author: mstewart
*   \brief      HUB's watchdog supervision: the SE table (see WDGM_config.h)
*/
/***************************************************************************************************
**                              Includes                                                          **
***************************************************************************************************/
#include "WDGM_config.h"
#include "WDG_HW_STM32.h"
#include "HAL_TIM.h"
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

/* The hardware watchdog: the STM32's IWDG, held while a debugger halts the core so a breakpoint does not reset the part */
STATIC const WDG_HW_cfg_st wdgm_hub_hw_cfg_s =
{
    .timeout_ms    = WDGM_HUB_WDG_TIMEOUT_MS,
    .window_ms     = 0u,
    .stop_in_debug = TRUE
};

/***************************************************************************************************
**                              Private Function Prototypes                                       **
***************************************************************************************************/
STATIC pass_fail_et wdgm_hub_timer_start( void (*callback_func_p)( void ), u16_t period_ms );

/* An expiry is not recorded anywhere yet (expired_func_p is NULL_P): the watchdog resets the part, and WDGM_get_expired_se() is only readable
   from a debugger before that. Where it is to be kept (the shared RAM, the NVM) is to be decided: the shared RAM is BM, FBL and APP's fixed layout */
const WDGM_cfg_st wdgm_hub_cfg_s =
{
    .se_table             = wdgm_hub_se_table_s,
    .num_se               = (u8_t)HUB_SE_COUNT,
    .grace_cycles         = HUB_SE_GRACE_CYCLES,
    .expired_func_p       = NULL_P,

    .trigger_condition_ms = WDGM_HUB_TRIGGER_CONDITION_MS,
    .timer_period_ms      = WDGM_HUB_GPT_PERIOD_MS,
    .timer_start_func_p   = wdgm_hub_timer_start,

    .hw_cfg_p             = &wdgm_hub_hw_cfg_s,
    .hw_init_func_p       = WDG_HW_STM32_init,
    .hw_kick_func_p       = WDG_HW_STM32_kick,
    .hw_was_reset_func_p  = WDG_HW_STM32_was_reset_by_watchdog
};

/***************************************************************************************************
**                              Private Functions                                                 **
***************************************************************************************************/
/*!
****************************************************************************************************
*
*   \brief         Start TIM2 as the watchdog's timer (the GPT): callback_func_p is called from its interrupt every period_ms
*
*   \author        MS
*
*   \param[in]     callback_func_p    What WDGM wants called (WDGM_timer_tick)
*   \param[in]     period_ms          The period
*
*   \return        PASS when the timer runs
*
*   \note          TIM2 is the watchdog's: not for a delay (HAL_TIM2_start() is the one-shot use of it)
*
***************************************************************************************************/
STATIC pass_fail_et wdgm_hub_timer_start( void (*callback_func_p)( void ), u16_t period_ms )
{
    HAL_TIM2_init();
    HAL_TIM2_register_callback( callback_func_p );

    return( HAL_TIM2_start_periodic_ms( period_ms ) );
}
/****************************** END OF FILE *******************************************************/