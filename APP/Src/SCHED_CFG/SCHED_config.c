/*! \file
*               Author: mstewart
*   \brief      Application schedule table - which function runs at what rate
*
*   \details    The whole application schedule in one place. Add a line to run something
*               periodically; there is nothing else to touch. SCHED_tick() is the SysTick callback,
*               so this table is everything that runs from the tick. Entries due on the same tick run
*               in table order, so the order below is a dependency order where it matters.
*/
/***************************************************************************************************
**                              Includes                                                          **
***************************************************************************************************/
#include "SCHED_config.h"
#include "TIME_MGR.h"
#include "WDGM_config.h"
#include "CANIF.h"
#include "UDS.h"
#include "UDS_CLIENT.h"
#include "DID_POLL.h"
#include "INTEGRATION_STUBS.h"
#include "BTN_MGR.h"
#include "BUZZER.h"
#include "RF_MGR.h"
#include "SENSOR_NET.h"
#include "MSG_SCHED.h"
#include "HMI_SH1106.h"
#include "CPS.h"
#include "VEHICLE_SIM_config.h"

/***************************************************************************************************
**                              Private Function Prototypes                                       **
***************************************************************************************************/
STATIC void sched_cfg_mcp2515_tick( void );
STATIC void sched_cfg_cantp_tick( void );
STATIC void sched_cfg_diag_gw_tick( void );
STATIC void sched_cfg_canif_tick( void );
STATIC void sched_cfg_uds_tick( void );
STATIC void sched_cfg_erx_mgr_tick( void );
#if ( HW_VARIANT == SUPER_PILL )
STATIC void sched_cfg_buzzer_tick( void );
STATIC void sched_cfg_btn_mgr_tick( void );
#endif /* HW_VARIANT == SUPER_PILL */
STATIC void sched_cfg_cps_tick( void );
STATIC void sched_cfg_aps_tick( void );
STATIC void sched_cfg_engine_sim_tick( void );

/***************************************************************************************************
**                              Data declarations and definitions                                 **
***************************************************************************************************/
extern BUZZER_instance_st buzzer_instance_s;
extern CPS_instance_st    cps_crank_instance_s;

/*  Callout                          Period                 Offset
    -------------------------------  ---------------------  ------ */
STATIC const SCHED_entry_st app_sched_table_s[] =
{
	{ TIME_MGR_increment_time,            SCHED_PERIOD_10MS,     0u },
	{ sched_cfg_mcp2515_tick,         SCHED_PERIOD_2MS,      0u },
	{ sched_cfg_diag_gw_tick,         SCHED_PERIOD_2MS,      0u },
	{ UDS_CLIENT_tick,                SCHED_PERIOD_10MS,     0u },
	{ DID_POLL_tick,                 SCHED_PERIOD_100MS,    0u },
	{ sched_cfg_canif_tick,           SCHED_PERIOD_2MS,      0u },
	{ sched_cfg_cantp_tick,           SCHED_PERIOD_2MS,      0u },
	{ sched_cfg_uds_tick,             SCHED_PERIOD_10MS,     0u },
	{ MSG_SCHED_tick,                 SCHED_PERIOD_20MS,     0u },
	{ sched_cfg_cps_tick,             SCHED_PERIOD_20MS,     0u },
	{ sched_cfg_aps_tick,             SCHED_PERIOD_20MS,     0u },
#if ( HW_VARIANT == SUPER_PILL )
	/* Not fitted on BLUE_PILL (CAN, ERX and UDS only): the display and buzzer, WiFi and cloud, the onboard button,
	   the radio, and the vehicle simulation. The vehicle simulation keeps its order - the TCU feeds the engine
	   simulation, which feeds the clusters. */
	{ HMI_SH1106_tick,                SCHED_PERIOD_10MS,     SCHED_PERIOD_2MS },   /* blocking OLED writes (~6 ms): the gateway's next passes wait for them */
	{ sched_cfg_buzzer_tick,          SCHED_PERIOD_20MS,     0u },
	{ ESP01_tick,                     SCHED_PERIOD_10MS,     0u },
	{ WIFI_tick,                      SCHED_PERIOD_10MS,     0u },   /* after ESP01_tick, before TB_tick */
	{ TB_tick,                        SCHED_PERIOD_10MS,     0u },
	{ sched_cfg_btn_mgr_tick,         SCHED_PERIOD_20MS,     0u },
	{ RF_MGR_tick,                    SCHED_PERIOD_10MS,     0u },
	{ SENSOR_NET_tick,                SCHED_PERIOD_10MS,     0u },   /* after RF_MGR_tick */
	{ GKT_SHIFTER_tick,               SCHED_PERIOD_20MS,     0u },
	{ TCU_tick,                       SCHED_PERIOD_20MS,     0u },
	{ app_tcu_gear_state_local_relay, SCHED_PERIOD_20MS,     0u },   /* right after TCU_tick */
	{ sched_cfg_engine_sim_tick,      SCHED_PERIOD_20MS,     0u },
	{ app_engine_sim_cluster_relay,   SCHED_PERIOD_20MS,     0u },   /* right after the engine simulation */
	{ MQB_CLUSTER_tick,               SCHED_PERIOD_20MS,     0u },
	{ MRA_CLUSTER_tick,               SCHED_PERIOD_20MS,     0u },
#endif /* HW_VARIANT == SUPER_PILL */
	{ NVM_GEN2_tick,                  SCHED_PERIOD_50MS,     0u },
	{ sched_cfg_erx_mgr_tick,         SCHED_PERIOD_20MS,     0u },   /* the ERX folder: lost ERXs, port faults, and the ticks of AUTOCFG (autocfg_enabled is FALSE: no master) and RF_AGG */

	/* Last, so it judges a whole pass, and grants the watchdog's credit (the GPT kicks on it) only while every supervised row (WDGM_config.c) ran as often as expected:
	   a callout that hangs part-way through, or a row that stopped, stops the credit */
	{ WDGM_tick,                      WDGM_HUB_CYCLE_MS,     0u }
};

const SCHED_cfg_st app_sched_cfg_s =
{
	.table_p     = app_sched_table_s,
	.num_entries = (u8_t)( sizeof( app_sched_table_s ) / sizeof( app_sched_table_s[0u] ) ),
	.tick_ms     = SCHED_TICK_RATE_MSECS
};

/***************************************************************************************************
**                              Private Functions                                                 **
***************************************************************************************************/
/*!
****************************************************************************************************
*
*   \brief         Schedule wrappers for ticks that take an instance
*
*   \author        MS
*
*   \return        none
*
*   \note          SCHED callouts are void( void ), so these bind each instance-taking tick to the
*                  instance it runs on. Kept as real functions rather than casting a function
*                  pointer, which keeps the table type-safe.
*
***************************************************************************************************/
STATIC void sched_cfg_mcp2515_tick( void )
{
	MCP2515_tick( &mcp2515_can2_instance_s );
}

STATIC void sched_cfg_cantp_tick( void )
{
	CANTP_tick( &app_cantp_instance_s );
	CANTP_tick( &app_cantp2_instance_s );
}

/*!
****************************************************************************************************
*
*   \brief         The rows the watchdog supervises: the task, then its checkpoint (WDGM_config.h)
*
***************************************************************************************************/
STATIC void sched_cfg_diag_gw_tick( void )
{
	DIAG_GW_tick();
	WDGM_checkpoint( (u8_t)HUB_SE_DIAG_GW );
}

STATIC void sched_cfg_canif_tick( void )
{
	CANIF_tick();
	WDGM_checkpoint( (u8_t)HUB_SE_CANIF );
}

STATIC void sched_cfg_uds_tick( void )
{
	UDS_tick();
	WDGM_checkpoint( (u8_t)HUB_SE_UDS );
}

STATIC void sched_cfg_erx_mgr_tick( void )
{
	ERX_MGR_tick();
	WDGM_checkpoint( (u8_t)HUB_SE_ERX_MGR );
}
#if ( HW_VARIANT == SUPER_PILL )
STATIC void sched_cfg_buzzer_tick( void )
{
	BUZZER_tick( &buzzer_instance_s );
}

STATIC void sched_cfg_btn_mgr_tick( void )
{
	BTN_MGR_tick( &btm_mgr_instance_s );
}
#endif /* HW_VARIANT == SUPER_PILL */

STATIC void sched_cfg_cps_tick( void )
{
	CPS_tick( &cps_crank_instance_s );
}

STATIC void sched_cfg_aps_tick( void )
{
	APS_tick( &aps_pedal_instance_s );
}

STATIC void sched_cfg_engine_sim_tick( void )
{
	ENGINE_SIM_tick( &engine_sim_instance_s );
}

/****************************** END OF FILE *******************************************************/
