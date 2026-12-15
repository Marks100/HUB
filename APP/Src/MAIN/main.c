#include "INTEGRATION_STUBS.h"
#include "CLK_STM32F1.h"
#include "CHKSUM.h"
#include "HAL_BRD.h"
#include "HAL_ADC.h"
#include "HAL_TIM.h"
#include "HAL_SPI.h"
#include "HAL_UART.h"
#include "DWT.h"
#include "UID.h"
#include "RNG.h"
#include "WDG.h"
#include "WDGM_config.h"
#include "stm32f10x_dbgmcu.h"
#include "DBG_MGR.h"
#include "BTN_MGR.h"
#include "ROTARY_MGR.h"
#include "HMI_SH1106.h"
#include "MENU_NAV.h"
#include "HAL_I2C.h"
#include "TIME_MGR.h"
#include "SCHED_config.h"
#include "WS2811.h"
#include "RF_MGR.h"
#include "SENSOR_NET.h"
#include "AP_MSG.h"
#include "NRF24.h"
#include "NVM_GEN2.h"
#include "APP_NVM_BLOCKS.h"
#include "BUZZER.h"
#include "CTRL_AXIS.h"
#include "nvic_driver.h"
#include "scb_driver.h"
#include "MCU_JUMP.h"
#include "TB_CBK.h"
#include "TJA1051.h"
#include "HAL_CAN.h"
#include "CPS.h"
#include "VEHICLE_SIM_config.h"
#include "VER.h"
#include "UDS_config.h"
#include "BOOT_HANDOFF.h"
#include "VPM_CLIENT.h"
#include "VPM_config.h"
#include "TYRE_DATA.h"
#include "DID_POLL.h"
#include "DATASET_config.h"

extern u32_t __isr_vector_start;   /* Linker symbol - APP/linker_script/STM32F103C8_flash.ld */

#if ( HW_VARIANT == SUPER_PILL )
/*!
****************************************************************************************************
*
*   \brief         Give TYRE_DATA DATASET0's payload, if BM accepted the dataset
*
*   \author        mstewart
*
*   \return        none
*
*   \note          DATASET_get_payload() gives NULL_P and 0 for a dataset BM did not accept, which TYRE_DATA reads as an empty table.
*
***************************************************************************************************/
STATIC void app_init_tyre_data( void )
{
    const u8_t* payload_p   = NULL_P;
    u32_t       payload_len = 0u;

    (void)DATASET_get_payload( DATASET_TYRE_PRESSURES, &payload_p, &payload_len );

    TYRE_DATA_init( payload_p, payload_len );
}
#endif /* HW_VARIANT == SUPER_PILL */

void app_main( void )
{
   MCU_JUMP_set_vector_table( (u32_t)&__isr_vector_start );

   CLK_STM32F1_init( &hse8_72mhz_s );
   BOOT_HANDOFF_init();

   NVM_GEN2_init( &nvm_gen2_hw_interface_s );
   NVM_GEN2_register_blocks( app_nvm_gen2_block_table_s, app_nvm_gen2_block_count_s );
   (void)APP_read_fbl_fingerprint( &app_fbl_fingerprint_g );
   (void)APP_read_fbl_boot_count( &app_fbl_boot_count_g );
   (void)APP_read_fbl_download_attempt_count( &app_fbl_download_attempt_count_g );
   (void)APP_read_fbl_dataset_download_count( &app_fbl_dataset_download_count_g );

   /* A flash write was accepted (0x3D WriteMemoryByAddress) that the FBL has not applied: APP does not program flash while it
      runs, so hand over to the FBL now, the first start after it. BM boots the FBL on the request flag, which the FBL clears, and
      comes back to APP once the write is made. Nothing else of APP has run yet. */
   VPM_CLIENT_init( &vpm_cfg_s );
   if( VPM_CLIENT_is_pending( &app_vpm_client_blk_g ) == TRUE )
   {
      BOOT_HANDOFF_set_fbl_request( TRUE );
      MCU_JUMP_software_reset();
   }

   DBG_MGR_init( &dbg_mgr_cfg_s, SystemCoreClock );
   DWT_init( SystemCoreClock );

   HAL_BRD_init();
   HAL_CAN_init();
   HAL_ADC_init();
   HAL_TIM3_init();
   HAL_TIM4_init_encoder();
   HAL_USART2_init();
   HAL_SPI1_init();
   HAL_I2C1_init();
   CHKSUM_init_hw_crc( &hw_crc_cfg_s );
   CPS_init( &cps_crank_instance_s, &cps_crank_cfg_s, SystemCoreClock );
   APS_init( &aps_pedal_instance_s, &aps_pedal_cfg_s );
   ENGINE_SIM_init( &engine_sim_instance_s, &engine_sim_cfg_s );
   UID_init();
   RNG_init( UID_get_unique_id_32() );

   VER_init();
   TIME_init( &time_cfg_s );
#if ( HW_VARIANT == SUPER_PILL )
   app_init_tyre_data();   /* after BOOT_HANDOFF_init(), before the menu that lists the table */
   HMI_SH1106_init( &hmi_sh1106_cfg_s );
   MENU_NAV_init();
   BUZZER_init( &buzzer_instance_s, &buzzer_func_table_s );
   WS2811_init( &ws2811_instance_s );
   /* Onboard button, NRF24 radio and ESP01 WiFi - not fitted on BLUE_PILL */
   BTN_MGR_init( &btm_mgr_instance_s, btm_mgr_control_s,
               btm_mgr_func_table_s, BTM_MGR_FUNC_TABLE_SIZE( btm_mgr_func_table_s ),
               NULL_P, 0u, BTN_MGR_TICK_TIME_MS );
   NRF24_init( &nrf24_instance_s );
   RF_MGR_init( &rf_mgr_cfg_s, RF_MGR_SETUP_RX );
   SENSOR_NET_init();
   AP_MSG_init();
   ESP01_init( &esp01_cfg_s );
   HAL_USART2_set_rx_callback( ESP01_uart_byte_rx );
   WIFI_init( &wifi_cfg_s );
   TB_CBK_init( &tb_cfg_s );
   TB_init( &tb_cfg_s );
   TCU_init( &tcu_cfg_s );
   GKT_SHIFTER_init( &gkt_shifter_cfg_s );
   MRA_CLUSTER_init( &mra_cluster_cfg_s );
#endif /* HW_VARIANT == SUPER_PILL */
   TJA1051_init( &tja1051_main_instance_s, &tja1051_func_s, &tja1051_cfg_s );
   (void)PDUR_init( pdur_routing_table_s, pdur_num_routes_s );
   MSG_SCHED_init( &msg_sched_cfg_s );

   CANTP_init( &app_cantp_instance_s, &app_cantp_cfg_s );
   CANTP_init( &app_cantp2_instance_s, &app_cantp2_cfg_s );
   MCP2515_init( &mcp2515_can2_instance_s, &mcp2515_can2_func_s, &mcp2515_can2_cfg_s );
   CANIF_init( canif_channels_s, (u8_t)APP_CAN_NUM_CHANNELS, canif_tx_pdus_s, canif_num_tx_pdus_s );
   DIAG_GW_init( &app_diag_gw_cfg_s );
   UDS_CLIENT_init( &app_uds_client_cfg_s );
   DID_POLL_init();
   ERX_MGR_init( &app_erx_mgr_init_s );    /* inits AUTOCFG and RF_AGG too */
   HAL_CAN_set_rx_callback( APP_CAN_CH_MAIN, CANIF_rx_indication );

   UDS_init( &app_uds_init_cfg_s );

   /* The watchdog last, once the slow init is done. WDGM (the last row of the schedule) grants it credit every cycle, and TIM2 (the GPT) kicks it,
      at its own rate, while there is credit: the first grant must come within wdg_cfg_s.timeout_ms of this.
      It stops while a debugger halts the core: the IWDG otherwise runs on, and a halt of more than the timeout would reset the part. */
   DBGMCU_Config( DBGMCU_IWDG_STOP, ENABLE );
   (void)WDG_init( &wdg_cfg_s );
   (void)WDGM_init( &wdgm_hub_cfg_s );    /* a configuration that cannot be supervised is refused and never grants credit: the part resets */
   HAL_TIM2_init();
   HAL_TIM2_register_callback( wdgm_hub_gpt_callback );
   (void)HAL_TIM2_start_periodic_ms( WDGM_HUB_GPT_PERIOD_MS );

   SCHED_init( &app_sched_cfg_s );
   SYSTICK_init( &systick_cfg_s, SystemCoreClock );
   NVIC_EnableGlobalIRQ();
}

void main( void )
{
   app_main();

   /* Everything from here is interrupt driven: SysTick runs the scheduler */
   while(1);
}

/****************************** END OF FILE *******************************************************/
