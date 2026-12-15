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

/***************************************************************************************************
**                              Private Function Prototypes                                       **
***************************************************************************************************/
STATIC pass_fail_et wdgm_hub_timer_start( void (*callback_func_p)( void* ctx_p ), void* ctx_p, u16_t period_ms );
STATIC void          wdgm_hub_tim2_callback( void );

STATIC void (*wdgm_hub_tim2_func_s)( void* ctx_p ) = NULL_P;    /* what TIM2's interrupt calls, with its context */
STATIC void*  wdgm_hub_tim2_ctx_s                  = NULL_P;

/***************************************************************************************************
**                              Data declarations and definitions                                 **
***************************************************************************************************/
/* The hardware watchdog: the STM32's IWDG, held while a debugger halts the core so a breakpoint does not reset the part.
   Its timer is TIM2, started by wdgm_hub_timer_start() */
STATIC const WDG_HW_cfg_st wdgm_hub_hw_cfg_s =
{
    .timeout_ms         = WDGM_HUB_WDG_TIMEOUT_MS,
    .window_ms          = 0u,
    .stop_in_debug      = TRUE,
    .timer_period_ms    = WDGM_HUB_GPT_PERIOD_MS,
    .timer_start_func_p = wdgm_hub_timer_start
};

/* The watchdogs of the ECU: the part's own IWDG, which needs no context. A second one (an SBC's, WDG_HW_UJA1167A_driver) is another line, with its
   hardware configuration, its instance as ctx_p and its own credit */
STATIC const WDGM_device_cfg_st wdgm_hub_devices_s[] =
{
    {
        .driver_p             = &WDG_HW_STM32_driver,
        .hw_cfg_p             = &wdgm_hub_hw_cfg_s,
        .ctx_p                = NULL_P,
        .trigger_condition_ms = WDGM_HUB_TRIGGER_CONDITION_MS
    }
};

/* An expiry is not recorded anywhere yet (expired_func_p is NULL_P): the watchdog resets the part, and WDGM_get_expired_se() is only readable
   from a debugger before that. Where it is to be kept (the shared RAM, the NVM) is to be decided: the shared RAM is BM, FBL and APP's fixed layout */
const WDGM_cfg_st wdgm_hub_cfg_s =
{
    .se_table             = wdgm_hub_se_table_s,
    .num_se               = (u8_t)HUB_SE_COUNT,
    .grace_cycles         = HUB_SE_GRACE_CYCLES,
    .expired_func_p       = NULL_P,

    .device_table         = wdgm_hub_devices_s,
    .num_devices          = (u8_t)( sizeof( wdgm_hub_devices_s ) / sizeof( wdgm_hub_devices_s[0u] ) )
};

/***************************************************************************************************
**                              Private Functions                                                 **
***************************************************************************************************/
/*!
****************************************************************************************************
*
*   \brief         Start TIM2 as the watchdog's timer (the GPT): callback_func_p( ctx_p ) is called from its interrupt every period_ms
*
*   \author        MS
*
*   \param[in]     callback_func_p    What the driver wants called (its timer tick)
*   \param[in]     ctx_p              The driver's context, handed back to it (NULL_P for the IWDG)
*   \param[in]     period_ms          The period
*
*   \return        PASS when the timer runs
*
*   \note          TIM2 is the watchdog's: not for a delay (HAL_TIM2_start() is the one-shot use of it). Its callback has no argument, so the pair is kept here.
*                  Only the IWDG uses this today: a watchdog on a shared bus is given a different timer (a cyclic row of the schedule, not an interrupt)
*
***************************************************************************************************/
STATIC pass_fail_et wdgm_hub_timer_start( void (*callback_func_p)( void* ctx_p ), void* ctx_p, u16_t period_ms )
{
    wdgm_hub_tim2_func_s = callback_func_p;
    wdgm_hub_tim2_ctx_s  = ctx_p;

    HAL_TIM2_init();
    HAL_TIM2_register_callback( wdgm_hub_tim2_callback );

    return( HAL_TIM2_start_periodic_ms( period_ms ) );
}

/*!
****************************************************************************************************
*
*   \brief         TIM2's interrupt: the watchdog driver's tick, with the context it gave
*
***************************************************************************************************/
STATIC void wdgm_hub_tim2_callback( void )
{
    if( wdgm_hub_tim2_func_s != NULL_P )
    {
        wdgm_hub_tim2_func_s( wdgm_hub_tim2_ctx_s );
    }
}
/****************************** END OF FILE *******************************************************/