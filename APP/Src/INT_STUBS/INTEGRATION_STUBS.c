/***************************************************************************************************
**                              INTEGRATION_STUBS                                                 **
**  Board/peripheral wiring. The vehicle simulation config is in VEHICLE_SIM_config.c.             **
***************************************************************************************************/
#include "INTEGRATION_STUBS.h"
#include "PROJ_config.h"
#include "SCHED_config.h"
#include "VEHICLE_SIM_config.h"
#include "HAL_BRD.h"
#include "HAL_CAN.h"
#include "HAL_TIM.h"
#include "HAL_SPI.h"
#include "HAL_I2C.h"
#include "HAL_UART.h"
#include "nvic_driver.h"
#include "FLS_STM32F1.h"
#include "RF_MGR_NRF24.h"
#include "SENSOR_NET.h"
#include "AP_MSG.h"
#include "GKT_SHIFTER.h"
#include "TB_CBK.h"
#include "MENU_NAV.h"
#include "HEADER.h"
#include "TIME_MGR.h"

/***************************************************************************************************
**                              SYSTICK                                                           **
***************************************************************************************************/
const SYSTICK_cfg_st systick_cfg_s =
{
    .timeout_ms     = SCHED_TICK_RATE_MSECS,
    .systick_func_p = SCHED_tick
};

/***************************************************************************************************
**                              CHKSUM                                                            **
***************************************************************************************************/
const hw_crc_config_st hw_crc_cfg_s =
{
    .width             = HW_CRC_WIDTH_32BIT,
    .polynomial        = 0x04C11DB7UL,
    .seed              = 0xFFFFFFFFUL,
    .complement_result = TRUE
};

/***************************************************************************************************
**                              DBG_MGR                                                           **
***************************************************************************************************/
const DBG_MGR_cfg_st dbg_mgr_cfg_s =
{
    .mode_cycle_time    = SCHED_TICK_RATE_MSECS,
    .dwt_get_cnt_func_p = DWT_get_count
};

/***************************************************************************************************
**                              TIME                                                              **
***************************************************************************************************/
const TIME_cfg_st time_cfg_s =
{
    .time_increment_ms = SCHED_PERIOD_10MS   /* the TIME_increment_time() row in SCHED_config.c */
};

/***************************************************************************************************
**                              NVM                                                               **
***************************************************************************************************/
/* FBL and APP share these two pages - NVM_GEN2 keys records by block ID, and each image owns its own
   ID range, so neither can overwrite the other */
const NVM_GEN2_hw_interface_st nvm_gen2_hw_interface_s =
{
    .init_func      = FLS_STM32F1_init,
    .base_address   = NVM_BASE_ADDRESS,
    .partition_size = FLS_STM32F1_PAGE_SIZE,
    .total_size     = NVM_TOTAL_SIZE,
    .erase_func     = FLS_STM32F1_erase_sector,
    .write_func     = FLS_STM32F1_write_data,
    .write_align    = 2u    /* the STM32F1 programs a half-word at a time */
};

/***************************************************************************************************
**                              AUTOCFG and ERX_MGR (the HUB powers the ERX ports and follows the ERXs; it does not run the AUTOCFG protocol)  **
***************************************************************************************************/
/* The HUB controls the power of its ERX ports: each port's ERX supply enable is a pin, HIGH = on (HAL_config.h). ERX_MGR switches them, for
   AUTOCFG too: with autocfg_enabled FALSE, AUTOCFG_init() switches on the ports that have an ERX configured and nothing switches them off. */
STATIC void app_erx_mgr_port_power( u8_t port, off_on_et state )
{
    low_high_et level = ( state == ON ) ? HIGH : LOW;

    if( port == 0u )
    {
        HAL_BRD_set_pin_state( ERX_PORT_0_PWR_PORT, ERX_PORT_0_PWR_PIN, level );
    }
    else if( port == 1u )
    {
        HAL_BRD_set_pin_state( ERX_PORT_1_PWR_PORT, ERX_PORT_1_PWR_PIN, level );
    }
    else
    {
        /* The HUB has two ERX ports */
    }
}

/* ERX_MGR's one transmit goes down PDUR on one route, on the CAN ID it is given. The ERXs are on CAN2 (see the CANIF tables below) */
STATIC pass_fail_et app_erx_mgr_tx( u32_t id, u8_t* data_p, u16_t len )
{
    COMSTACK_pdu_info_st info;

    info.sdu_p   = data_p;
    info.sdu_len = len;
    info.id_p    = &id;

    return( PDUR_tx( APP_PDU_ERX_TX, &info ) );
}

/* AUTOCFG runs without its master (autocfg_enabled DISABLE): it only powers the ports this says are on, and the HUB has an ERX on each of its two */
STATIC const off_on_et app_erx_port_power_s[AUTOCFG_V2_MAX_PORTS] = { ON, ON };

/* The ERX folder's configuration, all of it in one: ERX_MGR's hardware hooks, where each ERX is to live, and the init of RF_AGG and AUTOCFG, which
   ERX_MGR_init() passes on. */
const ERX_MGR_init_st app_erx_mgr_init_s =
{
    .port_pwr_ctrl       = app_erx_mgr_port_power,
    .tx_func_p           = app_erx_mgr_tx,

    /* Where each ERX the HUB follows and powers is to live: its ISO position, by port and slot, at most ERX_MGR_MAX_ERX_PER_PORT
       per port. A port with no ERX is not powered. */
    .positions           =
    {
        .iso_position    =
        {
            { APP_ISO_AXLE_1_CENTRE },        /* port 0: slot 0, then 1, 2... */
            { APP_ISO_AXLE_1_OUTER_LEFT }     /* port 1 */
        }
    },

    /* No consumer for the finished RF frames yet: they are put together and dropped */
    .rf_agg              =
    {
        .info_complete   = NULL_P
    },

    .autocfg             =
    {
        .autocfg_enabled = DISABLE,
        .port_power_p    = app_erx_port_power_s
    }
};

/***************************************************************************************************
**                              WDGM - the IWDG, kicked from SCHED                                 **
***************************************************************************************************/
#define WDGM_KICK_PERIOD_MS                     ( 10u )     /* the SCHED row that kicks: SCHED_PERIOD_10MS */

/* The IWDG has no interrupt here: its timer is a SCHED row, wdgm_sched_kick_tick(). A stuck main loop stops the rows, so the kicks stop too */
STATIC void (*wdgm_kick_func_s)( void* ctx_p ) = NULL_P;
STATIC void*  wdgm_kick_ctx_s                  = NULL_P;

STATIC pass_fail_et wdgm_kick_timer_start( void (*callback_func_p)( void* ctx_p ), void* ctx_p, u16_t period_ms )
{
    wdgm_kick_func_s = callback_func_p;
    wdgm_kick_ctx_s  = ctx_p;

    return( ( period_ms == WDGM_KICK_PERIOD_MS ) ? PASS : FAIL );
}

void wdgm_sched_kick_tick( void )
{
    if( wdgm_kick_func_s != NULL_P )
    {
        wdgm_kick_func_s( wdgm_kick_ctx_s );
    }
}

STATIC const WDG_HW_cfg_st wdgm_hw_cfg_s =
{
    .timeout_ms         = 5000u,
    .window_ms          = 0u,
    .stop_in_debug      = FALSE,
    .timer_period_ms    = WDGM_KICK_PERIOD_MS,
    .timer_start_func_p = wdgm_kick_timer_start
};

STATIC const WDGM_device_cfg_st wdgm_devices_s[] =
{
    {
        .driver_p             = &WDG_HW_STM32_driver,
        .hw_cfg_p             = &wdgm_hw_cfg_s,
        .ctx_p                = NULL_P,
        .trigger_condition_ms = 50u
    }
};

const WDGM_cfg_st wdgm_cfg_s =
{
    .se_table       = NULL_P,
    .num_se         = 0u,
    .grace_cycles   = 0u,
    .expired_func_p = NULL_P,
    .device_table   = wdgm_devices_s,
    .num_devices    = 1u
};

#if ( HW_VARIANT == SUPER_PILL )
/* Not fitted on BLUE_PILL: the display, buzzer and LEDs, the onboard button, the NRF24 radio, and the ESP01 WiFi with its cloud link */
/***************************************************************************************************
**                              HMI_SH1106 (OLED + encoder + buttons panel)                       **
***************************************************************************************************/
/* TIM4's encoder belongs to this panel - a second ROTARY_MGR instance on it would fire on every detent */
const HMI_SH1106_cfg_st hmi_sh1106_cfg_s =
{
    .i2c_write_func_p        = HAL_I2C_write_registers,
    .i2c_address             = SH1106_I2C_ADDR_DEFAULT,
    .contrast                = SH1106_DEFAULT_CONTRAST,
    /* Mounted rotated 180 degrees - both axes together, not one (that would mirror) */
    .flip_horizontal         = TRUE,
    .flip_vertical           = TRUE,

    .enc_mode                = ROTARY_MODE_HARDWARE_TIMER,
    .enc_get_count_func_p    = HAL_TIM_ENC_get_counter,
    .enc_cnt_max             = 0xFFFFu,
    .enc_reverse_direction   = FALSE,
    .enc_counts_per_detent   = 4u,   /* TIM4 decodes x4 */

    .btn_read_select_func_p  = HAL_BRD_read_panel_select_btn,
    .btn_read_confirm_func_p = HAL_BRD_read_panel_confirm_btn,
    .btn_read_back_func_p    = HAL_BRD_read_panel_back_btn,
    .btn_inverted            = TRUE,

    .tick_rate_ms            = SCHED_PERIOD_10MS,
    .refresh_period_ms       = 50u,

    /* HMI_SH1106_tick() runs in the SysTick ISR */
    .critical_enter_func_p   = NVIC_DisableGlobalIRQ,
    .critical_exit_func_p    = NVIC_EnableGlobalIRQ,

    .buzzer_p                = &buzzer_instance_s,
    .beep_on_rotate          = TRUE,
    .beep_on_press           = TRUE,
    .beep_ms                 = BUZZER_SHORT_BEEP_MS,

    .on_input_func_p         = MENU_NAV_on_input,
    .draw_func_p             = MENU_NAV_draw
};

/***************************************************************************************************
**                              BUZZER                                                            **
***************************************************************************************************/
const BUZZER_func_table_st buzzer_func_table_s =
{
    .buzzer_start_func_p = HAL_TIM3_start,
    .buzzer_stop_func_p  = HAL_TIM3_stop
};

BUZZER_instance_st buzzer_instance_s;

/***************************************************************************************************
**                              WS2811                                                            **
***************************************************************************************************/
STATIC u32_t ws2811_leds_s[3u];

WS2811_instance_st ws2811_instance_s =
{
    .led_array_p        = ws2811_leds_s,
    .num_leds           = 3u,
    .brightness         = WS2811_BRIGHTNESS_DEFAULT,
    .disable_irq_func_p = NVIC_DisableGlobalIRQ,
    .enable_irq_func_p  = NVIC_EnableGlobalIRQ
};

/***************************************************************************************************
**                              BTN_MGR                                                           **
***************************************************************************************************/
const BTN_MGR_func_table_st btm_mgr_func_table_s[3] =
{
    { "ONBOARD", TRUE, HAL_BRD_read_onboard_btn, WIFI_restart, NULL_P },
};

/* Separate instance from the HMI panel's, so the two button sets can't form combinations with each
   other. Storage is here because BTN_MGR allocates none. */
BTN_MGR_control_st  btm_mgr_control_s[BTM_MGR_FUNC_TABLE_SIZE( btm_mgr_func_table_s )];
BTN_MGR_instance_st btm_mgr_instance_s;

/***************************************************************************************************
**                              NRF24                                                             **
***************************************************************************************************/
NRF24_instance_st nrf24_instance_s =
{
    .ce_pin_func_p         = HAL_BRD_NRF24_set_ce_pin_state,
    .cs_pin_func_p         = HAL_BRD_NRF24_spi_slave_select,
    .spi_func_p            = HAL_SPI1_write_and_read_data,
    .us_delay_func_p       = DWT_delay_us,
    .packet_tx_conf_func_p = RF_MGR_tx_complete,
    .packet_rx_func_p      = RF_MGR_frame_received
};

/***************************************************************************************************
**                              RF_MGR                                                            **
***************************************************************************************************/
STATIC const RF_MGR_NRF24_chip_st rf_mgr_nrf24_chip_s =
{
    .nrf24_p = &nrf24_instance_s,
    .config  = NRF24_HUB_CONFIG
};

const RF_MGR_cfg_st rf_mgr_cfg_s =
{
    .driver_p        = &RF_MGR_NRF24_driver,
    .chip_p          = &rf_mgr_nrf24_chip_s,
    .tx_timeout_ms   = 0u,
    .activity_func_p = HAL_BRD_toggle_onboard_led
};

/***************************************************************************************************
**                              ESP01                                                             **
***************************************************************************************************/
/* Must be more than 1 tick - the timestamp can be a tick stale, so exactly 1 tick can fire with
   almost no real silence. The +1 guarantees a full tick of gap before a frame counts as complete. */
#define ESP01_INTER_BYTE_TIMEOUT_MS     ( SCHED_PERIOD_10MS + 1u )

const ESP01_cfg_st esp01_cfg_s =
{
    .initial_mode                 = ESP01_STA,
    .uart_tx_func_p               = HAL_USART2_send_data,
    .network_packet_rx_callback_p = WIFI_esp01_rx_handler,
    .inter_byte_timeout_ms        = ESP01_INTER_BYTE_TIMEOUT_MS
};

/***************************************************************************************************
**                              WIFI                                                              **
***************************************************************************************************/
STATIC void on_wifi_send_complete( pass_fail_et result )
{
    if( result == PASS )
    {
        TB_notify_event( TB_EVENT_SEND_COMPLETE );
    }
    else
    {
        /* A failed send means the link is already dead - take the connection-lost path so TB stops
           sending, rather than waiting for the 90s staleness timeout */
        TB_notify_event( TB_EVENT_CONNECTION_LOST );
    }
}

const WIFI_config_st wifi_cfg_s =
{
    .ssid                     = (const u8_t*)"BTHub6-TFH6",
    .password                 = (const u8_t*)"4YEWArmQiDHL",
    .ap_ssid                  = (const u8_t*)"HUB_AP",
    .ap_password              = (const u8_t*)"hubpassword",
    .ap_channel               = 6u,
    .ap_encryption            = 3u,   /* WPA2_PSK */
    .ap_ip                    = (const u8_t*)AP_MSG_AP_IP,
    .mode                     = (WIFI_mode_et)WIFI_STARTUP_MODE,
    .client_link_id           = 4u,   /* top of the 0-4 range - server clients take the free links from 0 */
    .rx_callback_p            = tb_mqtt_rx_handler,
    .server_port              = AP_MSG_SERVER_PORT,   /* text sent to it is shown on the Messages screen */
    .server_rx_callback_p     = AP_MSG_on_rx,
    .server_on_station        = ( WIFI_SERVER_ON_STATION == 1u ) ? TRUE : FALSE,
    .send_complete_callback_p = on_wifi_send_complete,
    .rssi_polling_enabled     = TRUE
};

/***************************************************************************************************
**                              TB (ThingsBoard)                                                  **
***************************************************************************************************/
TB_config_st tb_cfg_s =
{
    .broker           = "thingsboard.cloud",
    .port             = 1883u,
    .client_id        = "HUB_DEVICE",
    .token            = "wHngu0Owdj1xt4pfhFdS",
    .send_func_p      = WIFI_send,
    .telemetry_topics = tb_telemetry_topics_s,
    .num_telemetry    = 0u,   /* set by TB_CBK_init() */
    .rpc_handlers     = tb_rpc_handlers_s,
    .num_rpc_handlers = 0u    /* set by TB_CBK_init() */
};
#endif /* HW_VARIANT == SUPER_PILL */

/***************************************************************************************************
**                              TJA1051 CAN transceiver                                           **
***************************************************************************************************/
const TJA1051_func_st tja1051_func_s =
{
    .en_pin_set = HAL_BRD_TJA1051_set_en_pin,
    .s_pin_set  = NULL_P
};

const TJA1051_config_st tja1051_cfg_s =
{
    .initial_mode   = TJA1051_MODE_NORMAL,
    .event_callback = NULL_P
};

TJA1051_instance_st tja1051_main_instance_s;

/***************************************************************************************************
**                              CAN IDs                                                           **
***************************************************************************************************/
/* Same IDs as FBL - safe to reuse, BM only ever runs one of APP/FBL at a time */
#define APP_UDS_REQUEST_ID      ( 0x700u )
#define APP_UDS_RESPONSE_ID     ( 0x600u )
#define APP_CAN_RX_ID           ( 0x7E0u )
#define APP_CAN_TX_ID           ( 0x7E8u )

/***************************************************************************************************
**                              CANTP                                                             **
***************************************************************************************************/
/* The instance is state only (no initializer, so .bss); CANTP_init() copies its configuration in from the const table below */
CANTP_instance_st app_cantp_instance_s;

/* Shared by CANTP reassembly and UDS responses */
u8_t app_uds_buffer_g[ APP_UDS_BUFFER_SIZE ];

const CANTP_cfg_st app_cantp_cfg_s =
{
    .rx_indication_func_p = PDUR_rx_data,
    .tx_confirm_func_p    = PDUR_tx_confirmation,
    .can_tx_func_p        = CANIF_transmit,
    .rx_buffer_p          = app_uds_buffer_g,
    .rx_buffer_size       = APP_UDS_BUFFER_SIZE,

    /* { N-PDU received on, N-PDU sent on, PDUR route a request goes up to, PDUR route a response is sent on } */
    .tp_ids               = { { APP_CANIF_PDU_UDS_FUNC_RX, APP_CANIF_PDU_UDS_FUNC_TX, APP_PDU_UDS_FUNCTIONAL, APP_PDU_UDS_FUNCTIONAL },
                              { APP_CANIF_PDU_UDS_PHYS_RX, APP_CANIF_PDU_UDS_PHYS_TX, APP_PDU_UDS_PHYSICAL,   APP_PDU_UDS_PHYSICAL } },
    .st_min               = 10u,
    .rx_block_size        = 10u,
    .N_Cr                 = CANTP_DEFAULT_N_CR,
    .N_Bs                 = CANTP_DEFAULT_N_BS
};

/* CAN2: the HUB as client to the nodes, with its own reassembly buffer. It talks to one virtual node (one pair) -
   DIAG_GW hands it the replies on its receive N-PDU, and everything it sends goes down as the one transmit N-PDU */
CANTP_instance_st app_cantp2_instance_s;
u8_t              app_cantp2_rx_buffer_g[ APP_NODE_RESPONSE_BUFFER_SIZE ];

const CANTP_cfg_st app_cantp2_cfg_s =
{
    .rx_indication_func_p = PDUR_rx_data,
    .tx_confirm_func_p    = PDUR_tx_confirmation,
    .can_tx_func_p        = CANIF_transmit,   /* the transmit N-PDU covers every node request ID: DIAG_GW_local_reserve() sets the node's */
    .rx_buffer_p          = app_cantp2_rx_buffer_g,
    .rx_buffer_size       = APP_NODE_RESPONSE_BUFFER_SIZE,
    .tp_ids               = { { APP_CANIF_PDU_HUB_RX, APP_CANIF_PDU_HUB_TX, APP_PDU_NODE_DIAG, APP_PDU_NODE_DIAG } },
    .st_min               = 10u,
    .rx_block_size        = 10u,
    .N_Cr                 = CANTP_DEFAULT_N_CR,
    .N_Bs                 = CANTP_DEFAULT_N_BS
};

/***************************************************************************************************
**                              MCP2515 (CAN2)                                                    **
***************************************************************************************************/
/* Shares SPI1 with the NRF24, so only ever ticked from the scheduler. The ERXs run at 125 kbit/s: 8 MHz crystal,
   BRP 3 so a time quantum is 1 us, 8 TQ a bit (sync 1, prop 2, PS1 3, PS2 2), sample point 75 %. */
const MCP2515_func_table_st mcp2515_can2_func_s =
{
    .spi_transfer_func_p  = HAL_SPI1_write_and_read_data,
    .cs_set_func_p        = HAL_BRD_MCP2515_spi_slave_select,
    .int_pin_get_func_p   = NULL_P,
    .rx_indication_func_p = CANIF_rx_indication
};

const MCP2515_cfg_st mcp2515_can2_cfg_s =
{
    .cnf1               = 0x03u,
    .cnf2               = 0x91u,
    .cnf3               = 0x01u,
    .initial_mode       = MCP2515_MODE_NORMAL,
    .tx_abort_ticks     = 50u,     /* MCP2515_tick() runs every 2 ms: a frame that has not got on the bus in 100 ms (nobody ACKs it, an ERX is unplugged) is aborted. A frame takes about 1 ms at 125 kbit/s */
    .rx_channel         = APP_CAN_CH_CAN2
};

MCP2515_instance_st mcp2515_can2_instance_s;

/***************************************************************************************************
**                              DIAG_GW (CAN1 tester <-> CAN2 node)                               **
***************************************************************************************************/
/* DIAG_GW relays the tester's and the nodes' frames between the two buses. A node's reply to the HUB's own
   request goes to the HUB's CANTP from here rather than through PDUR, because the decision is made before any
   CANTP sees a frame. Everything runs in one scheduler pass. */

/* Whichever node answered, the HUB's CANTP sees the virtual node's receive N-PDU */
STATIC void app_diag_gw_to_hub( const DIAG_GW_frame_st* frame_p )
{
    CANTP_rx_frame_received( &app_cantp2_instance_s, APP_CANIF_PDU_HUB_RX, frame_p->data, frame_p->dlc );
}

/* TEMPORARY bench counters for the gateway - remove them and app_diag_gw_tx() once it is proven */
volatile u32_t app_diag_gw_to_node_count_g   = 0u;
volatile u32_t app_diag_gw_to_tester_count_g = 0u;
volatile u32_t app_diag_gw_tx_fail_count_g   = 0u;

/* PDUR_tx of a frame on the CAN ID it came in with, counting the frames sent or queued per direction and the ones CANIF refused */
STATIC pass_fail_et app_diag_gw_tx( PDUR_pdu_id_t tx_pdu_id, u32_t id, u8_t* data_p, u16_t len )
{
    COMSTACK_pdu_info_st info;
    pass_fail_et         result;

    info.sdu_p   = data_p;
    info.sdu_len = len;
    info.id_p    = &id;
    result       = PDUR_tx( tx_pdu_id, &info );

    if( result != PASS )
    {
        app_diag_gw_tx_fail_count_g++;
    }
    else if( tx_pdu_id == (PDUR_pdu_id_t)APP_PDU_GW_NODE_TX )
    {
        app_diag_gw_to_node_count_g++;
    }
    else
    {
        app_diag_gw_to_tester_count_g++;
    }

    return( result );
}

/* The nodes' bus: the tester's requests, on every node's request ID */
STATIC pass_fail_et app_diag_gw_send_to_node( u32_t id, u8_t* data_p, u16_t len )
{
    return( app_diag_gw_tx( APP_PDU_GW_NODE_TX, id, data_p, len ) );
}

/* The tester's bus: the nodes' responses, on every node's response ID */
STATIC pass_fail_et app_diag_gw_send_to_tester( u32_t id, u8_t* data_p, u16_t len )
{
    return( app_diag_gw_tx( APP_PDU_GW_TESTER_TX, id, data_p, len ) );
}

/* The HUB's own CANTP sends its requests and flow controls on the one transmit N-PDU: addressed at the node it was granted */
STATIC pass_fail_et app_diag_gw_set_local_tx_id( u32_t id )
{
    return( CANIF_set_dynamic_tx_id( APP_CANIF_PDU_HUB_TX, id ) );
}

/* A node is the ISO position of an ERX, APP_ISO_POSITION_FIRST + node, which DIAG_GW passes. An ERX in its bootloader sends no heartbeat,
   so while the tester updates one ERX_MGR does not flag it lost. */
STATIC void app_diag_gw_node_update( u8_t iso_position, false_true_et updating )
{
    ERX_MGR_set_erx_updating( iso_position, updating );
}

/* The tester owns a node until it has been quiet longer than S3 (5 s) and P2* (5.5 s); the HUB then keeps it for
   at most 1 s per reply. Placeholders until the nodes' own values are known. */
const DIAG_GW_cfg_st app_diag_gw_cfg_s =
{
    .tester_idle_ms   = 5500u,
    .local_ms         = 1000u,
    .node_available_func_p = ERX_MGR_is_erx_available,    /* a node is the ISO position of an ERX, APP_ISO_POSITION_FIRST + node: only one that is configured and heard is reserved */
    .time_ms_func_p   = TIME_get_cumulative_run_time_ms,
    .send_to_node_func_p   = app_diag_gw_send_to_node,
    .send_to_tester_func_p = app_diag_gw_send_to_tester,
    .set_local_tx_id_func_p = app_diag_gw_set_local_tx_id,
    .to_local_func_p  = app_diag_gw_to_hub,
    .request_base_id  = APP_NODE_REQUEST_BASE_ID,
    .response_base_id = APP_NODE_RESPONSE_BASE_ID,
    .node_available_base = APP_ISO_POSITION_FIRST,
    .to_tester_fc_min_stmin_ms = 1u,    /* a frame is about 1 ms on CAN2 (125 kbit/s), and the MCP2515 driver, run every 2 ms, loads up to three: 1 ms a frame is the bus's own rate */
    .to_node_fc_min_stmin_ms   = 1u,    /* the MCP2515 has two receive buffers and is read every 2 ms: a node at 1 ms a frame fills two in that */
    .node_update_func_p        = app_diag_gw_node_update
};

/***************************************************************************************************
**                              CANIF                                                             **
***************************************************************************************************/
/* Plain-frame queues, one pair per channel */
STATIC CANIF_channel_state_st canif_main_state_s;
STATIC CANIF_channel_state_st canif_can2_state_s;

STATIC const CANIF_rx_pdu_st canif_main_rx_pdus_s[] =
{
    { APP_UDS_REQUEST_ID,           CANIF_TO_CANTP, APP_CANIF_PDU_UDS_FUNC_RX },
    { APP_CAN_RX_ID,                CANIF_TO_CANTP, APP_CANIF_PDU_UDS_PHYS_RX },
    { GKT_SHIFTER_STATE_CAN_ID,     CANIF_TO_PDUR,  APP_PDU_GKT_LEVER_RX },
    { GKT_SHIFTER_HEARTBEAT_CAN_ID, CANIF_TO_PDUR,  APP_PDU_GKT_HEARTBEAT_RX },
    /* tester -> node, through the gateway */
    { APP_NODE_REQUEST_BASE_ID,     CANIF_TO_PDUR,  APP_PDU_GW_TESTER, APP_NODE_REQUEST_LAST_ID },
};

/* DIAG_GW decides per frame whether a reply is the HUB's (its CANTP) or the tester's (CAN1) */
STATIC const CANIF_rx_pdu_st canif_can2_rx_pdus_s[] =
{
    { APP_NODE_RESPONSE_BASE_ID,   CANIF_TO_PDUR, APP_PDU_GW_NODE,           APP_NODE_RESPONSE_LAST_ID },
    { ERX_MGR_HEARTBEAT_BASE_ID + APP_ISO_POSITION_FIRST, CANIF_TO_PDUR, APP_PDU_ERX_HEARTBEAT_RX, ERX_MGR_HEARTBEAT_BASE_ID + APP_ISO_POSITION_LAST },
};

/* Row index = channel number. A second bus is one more row. */
const CANIF_channel_cfg_st canif_channels_s[APP_CAN_NUM_CHANNELS] =
{
    [APP_CAN_CH_MAIN] =
    {
        .send_frame      = HAL_CAN_send_frame,
        .ctrl_set_mode   = HAL_CAN_set_mode,
        .ctrl_get_status = HAL_CAN_get_status,
        .trcv_set_mode   = TJA1051_canif_set_mode,
        .trcv_inst_p     = &tja1051_main_instance_s,
        .rx_pdus_p       = canif_main_rx_pdus_s,
        .num_rx_pdus     = (u8_t)( sizeof( canif_main_rx_pdus_s ) / sizeof( canif_main_rx_pdus_s[0u] ) ),
        .state_p         = &canif_main_state_s,
        .cantp_p         = &app_cantp_instance_s
    },
    [APP_CAN_CH_CAN2] =
    {
        .send_frame_inst = MCP2515_send_frame,
        .send_inst_p     = &mcp2515_can2_instance_s,
        .rx_pdus_p       = canif_can2_rx_pdus_s,
        .num_rx_pdus     = (u8_t)( sizeof( canif_can2_rx_pdus_s ) / sizeof( canif_can2_rx_pdus_s[0u] ) ),
        .state_p         = &canif_can2_state_s
    }
};

/* The map from PDU ID to the channel and CAN ID it is sent on - the only place a transmit CAN ID is known.
   A plain-frame route's transmit PDU ID is its PDUR route ID. */
const CANIF_tx_pdu_st canif_tx_pdus_s[] =
{
    /* CANTP N-PDUs and the gateway: an entry with a last ID covers every node ID in its range */
    { APP_CANIF_PDU_UDS_FUNC_TX,  APP_CAN_CH_MAIN, 0u, APP_UDS_RESPONSE_ID },
    { APP_CANIF_PDU_UDS_PHYS_TX,  APP_CAN_CH_MAIN, 0u, APP_CAN_TX_ID },
    { APP_CANIF_PDU_HUB_TX,       APP_CAN_CH_CAN2, 0u, APP_NODE_REQUEST_BASE_ID,  APP_NODE_REQUEST_LAST_ID },

    /* Plain-frame routes */
    /* The gateway's: every node ID of its range, on the ID of the frame it relays */
    { APP_PDU_GW_NODE_TX,         APP_CAN_CH_CAN2, 0u, APP_NODE_REQUEST_BASE_ID,  APP_NODE_REQUEST_LAST_ID },
    { APP_PDU_GW_TESTER_TX,       APP_CAN_CH_MAIN, 0u, APP_NODE_RESPONSE_BASE_ID, APP_NODE_RESPONSE_LAST_ID },
    /* The ERX folder's */
    /* Its IDs are the folder's own: AUTOCFG_STATUS_MSG_ID (0x001), ERX_MGR_POWERSTAT_MSG_ID (0x100) and AUTOCFG_REQ_MESSAGE_ID (0x101) */
    { APP_PDU_ERX_TX,             APP_CAN_CH_CAN2, 0u, AUTOCFG_STATUS_MSG_ID,     AUTOCFG_REQ_MESSAGE_ID },
    /* Sensor slots, disabled - remove the // to enable. 0x105 clashes with MRA_CLUSTER_RPM_CAN_ID */
    //{ APP_PDU_SENSOR_BASE + 0u,  APP_CAN_CH_MAIN, 0u, 0x100u },
    //{ APP_PDU_SENSOR_BASE + 1u,  APP_CAN_CH_MAIN, 0u, 0x101u },
    //{ APP_PDU_SENSOR_BASE + 2u,  APP_CAN_CH_MAIN, 0u, 0x102u },
    //{ APP_PDU_SENSOR_BASE + 3u,  APP_CAN_CH_MAIN, 0u, 0x103u },
    //{ APP_PDU_SENSOR_BASE + 4u,  APP_CAN_CH_MAIN, 0u, 0x104u },
    //{ APP_PDU_SENSOR_BASE + 5u,  APP_CAN_CH_MAIN, 0u, 0x105u },
    //{ APP_PDU_SENSOR_BASE + 6u,  APP_CAN_CH_MAIN, 0u, 0x106u },
    //{ APP_PDU_SENSOR_BASE + 7u,  APP_CAN_CH_MAIN, 0u, 0x107u },
    //{ APP_PDU_SENSOR_BASE + 8u,  APP_CAN_CH_MAIN, 0u, 0x108u },
    //{ APP_PDU_SENSOR_BASE + 9u,  APP_CAN_CH_MAIN, 0u, 0x109u },
    //{ APP_PDU_SENSOR_BASE + 10u, APP_CAN_CH_MAIN, 0u, 0x10Au },
    //{ APP_PDU_SENSOR_BASE + 11u, APP_CAN_CH_MAIN, 0u, 0x10Bu },
    { APP_PDU_GKT_LED_TX,                                   APP_CAN_CH_MAIN, 0u, GKT_SHIFTER_LED_CAN_ID },
    { APP_PDU_GKT_BACKLIGHT_TX,                             APP_CAN_CH_MAIN, 0u, GKT_SHIFTER_BACKLIGHT_CAN_ID },
    { APP_PDU_TCU_GEAR_STATE_TX,                            APP_CAN_CH_MAIN, 0u, TCU_GEAR_STATE_CAN_ID },
    { APP_PDU_TCU_DYNAMICS_TX,                              APP_CAN_CH_MAIN, 0u, TCU_DYNAMICS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_IGNITION,       APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_IGNITION_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_KEY_STATUS,     APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_KEY_STATUS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_DOOR_STATUS,    APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_DOOR_STATUS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_RPM,            APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_RPM_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_SPEED,          APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_SPEED_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_TRANS1,         APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_TRANS1_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_GEARBOX_ALIVE,  APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_GEARBOX_ALIVE_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_DRIVE_MODE,     APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_DRIVE_MODE_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_COOLANT_TEMP,   APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_COOLANT_TEMP_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_ABS,            APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_ABS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_LIGHTS,         APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_LIGHTS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_LIGHTS2,        APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_LIGHTS2_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_BLINKERS,       APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_BLINKERS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_FUEL_LEVEL,     APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_FUEL_LEVEL_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_TRACTION,       APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_TRACTION_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_AIRBAG,         APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_AIRBAG_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_DISTRONIC,      APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_DISTRONIC_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_ENGINE_WARN,    APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_ENGINE_WARN_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_POWER_STEERING, APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_POWER_STEERING_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_TPMS,           APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_TPMS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_ASSIST_ERRORS,  APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_ASSIST_ERRORS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_SAFETY_ERRORS,  APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_SAFETY_ERRORS_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_BRAKE_FLUID,    APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_BRAKE_FLUID_CAN_ID },
    { APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_STEERING_BTNS,  APP_CAN_CH_MAIN, 0u, MRA_CLUSTER_STEERING_BTNS_CAN_ID },

    /* MQB cluster frames, disabled - remove the // to enable. Same order as MQB_CLUSTER_TX_MSG_LIST */
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_ENGINE_RPM,        APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_ENGINE_RPM_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_SPEED_ODOMETER,    APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_SPEED_ODOMETER_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_COOLANT_TEMP,      APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_COOLANT_TEMP_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_OIL_TEMP,          APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_OIL_TEMP_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_BOOST_PRESSURE,    APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_BOOST_PRESSURE_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_FUEL_LEVEL,        APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_FUEL_LEVEL_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_GEAR_SELECTOR,     APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_GEAR_SELECTOR_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_GEAR_DISPLAY,      APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_GEAR_DISPLAY_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_START_STOP,        APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_START_STOP_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_LIGHTING,          APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_LIGHTING_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_FOG_LIGHTS,        APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_FOG_LIGHTS_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_DOOR_STATUS,       APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_DOOR_STATUS_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_AMBIENT_TEMP,      APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_AMBIENT_TEMP_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_BACKLIGHT,         APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_BACKLIGHT_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_WASHER_FLUID,      APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_WASHER_FLUID_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_HANDBRAKE_BRAKE,   APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_HANDBRAKE_BRAKE_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_ABS_ESP,           APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_ABS_ESP_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_WHEEL_SPEEDS,      APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_WHEEL_SPEEDS_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_STEERING_ANGLE,    APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_STEERING_ANGLE_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_EPS_WARNING,       APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_EPS_WARNING_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_AIRBAG,            APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_AIRBAG_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_SEATBELT,          APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_SEATBELT_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_TPMS,              APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_TPMS_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_BRAKE_PAD_WEAR,    APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_BRAKE_PAD_WEAR_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_ACC,               APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_ACC_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_FRONT_ASSIST,      APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_FRONT_ASSIST_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_LANE_ASSIST,       APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_LANE_ASSIST_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_FATIGUE,           APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_FATIGUE_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_KEYLESS,           APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_KEYLESS_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_NM_SYNC,           APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_NM_SYNC_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_GATEWAY_HEARTBEAT, APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_GATEWAY_HEARTBEAT_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_HVAC_TEMP,         APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_HVAC_TEMP_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_UNMAPPED,          APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_UNMAPPED_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_IGNITION,          APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_IGNITION_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_AUDIO_TRACK,       APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_AUDIO_TRACK_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_NAV,               APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_NAV_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_PHONE_CALL,        APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_PHONE_CALL_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_NEEDLE_SWEEP,      APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_NEEDLE_SWEEP_CAN_ID },
    //{ APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_TRIP_RESET,        APP_CAN_CH_MAIN, 0u, MQB_CLUSTER_TRIP_RESET_CAN_ID },
};

const CANIF_cfg_st canif_cfg_s =
{
    .channels_p   = canif_channels_s,
    .num_channels = (u8_t)APP_CAN_NUM_CHANNELS,
    .tx_pdus_p    = canif_tx_pdus_s,
    .num_tx_pdus  = (u16_t)( sizeof( canif_tx_pdus_s ) / sizeof( canif_tx_pdus_s[0u] ) )
};

/***************************************************************************************************
**                              PDUR                                                              **
***************************************************************************************************/
/* PDUR's receive shape to ERX_MGR's heartbeat consumer: the CAN ID is the descriptor's meta data, as CANIF maps the whole range to the one route */
STATIC void app_pdur_erx_heartbeat_rx( PDUR_pdu_id_t pdu_id, const COMSTACK_pdu_info_st* info_p )
{
    (void)pdu_id;

    if( ( info_p != NULL_P ) && ( info_p->id_p != NULL_P ) )
    {
        ERX_MGR_receive_heartbeat( *info_p->id_p, info_p->sdu_p, info_p->sdu_len );
    }
}

/* PDUR's receive shape to DIAG_GW: the CAN ID is the descriptor's meta data, as CANIF maps the whole range to the one route */
STATIC void app_pdur_gw_tester_rx( PDUR_pdu_id_t pdu_id, const COMSTACK_pdu_info_st* info_p )
{
    (void)pdu_id;

    if( ( info_p != NULL_P ) && ( info_p->id_p != NULL_P ) )
    {
        DIAG_GW_rx( DIAG_GW_SRC_TESTER, *info_p->id_p, info_p->sdu_p, info_p->sdu_len );
    }
}

STATIC void app_pdur_gw_node_rx( PDUR_pdu_id_t pdu_id, const COMSTACK_pdu_info_st* info_p )
{
    (void)pdu_id;

    if( ( info_p != NULL_P ) && ( info_p->id_p != NULL_P ) )
    {
        DIAG_GW_rx( DIAG_GW_SRC_NODE, *info_p->id_p, info_p->sdu_p, info_p->sdu_len );
    }
}

/* Routes by PDU ID alone - no CAN ID, channel or medium. What a route sends with and receives from is the
   lower layer's: CANIF's receive and transmit tables, CANTP's pairs. */
const PDUR_route_st pdur_routing_table_s[] =
{
    /* Sensor slots, disabled - remove the // to enable */
    //[APP_PDU_SENSOR_BASE + 0u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 1u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 2u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 3u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 4u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 5u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 6u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 7u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 8u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 9u]  = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 10u] = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_SENSOR_BASE + 11u] = { .tx_func = CANIF_pdur_tx },

    /* Shifter frames go to GKT_SHIFTER's gateway, never straight to TCU */
    [APP_PDU_GKT_LEVER_RX]     = { .rx_func = app_pdur_gkt_lever_rx },
    [APP_PDU_GKT_HEARTBEAT_RX] = { .rx_func = app_pdur_gkt_heartbeat_rx },

    /* UDS_tx_confirmation releases the shared buffer once a response has actually gone out */
    [APP_PDU_UDS_FUNCTIONAL] =
    {
        .rx_func        = UDS_rx_indication,
        .tx_func        = CANTP_pdur_tx,
        .tx_ctx_p       = &app_cantp_instance_s,
        .txConfirmation = UDS_tx_confirmation
    },
    [APP_PDU_UDS_PHYSICAL] =
    {
        .rx_func        = UDS_rx_indication,
        .tx_func        = CANTP_pdur_tx,
        .tx_ctx_p       = &app_cantp_instance_s,
        .txConfirmation = UDS_tx_confirmation
    },

    /* The HUB's own requests to the nodes on CAN2 (DIAG_GW_local_reserve() picks the real node ID) */
    [APP_PDU_NODE_DIAG] =
    {
        .rx_func        = UDS_CLIENT_rx_indication,
        .tx_func        = CANTP_pdur_tx,
        .tx_ctx_p       = &app_cantp2_instance_s,
        .txConfirmation = UDS_CLIENT_tx_confirmation
    },

    /* The gateway: the CANIF receive tables map the tester's request IDs (CAN1) and the nodes' response IDs
       (CAN2) to these two routes, and DIAG_GW is told the ID so it knows the node. It sends the frames on
       through the two transmit routes: CANIF sends them on the ID they came in with */
    [APP_PDU_GW_TESTER]    = { .rx_func = app_pdur_gw_tester_rx },
    [APP_PDU_GW_NODE]      = { .rx_func = app_pdur_gw_node_rx },
    [APP_PDU_GW_TESTER_TX] = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_GW_NODE_TX]   = { .tx_func = CANIF_pdur_tx },

    /* ERX_MGR follows the ERXs' heartbeats: the ISO position is in the ID, which PDUR passes up */
    [APP_PDU_ERX_HEARTBEAT_RX] = { .rx_func = app_pdur_erx_heartbeat_rx },

    /* What ERX_MGR and AUTOCFG send to the ERXs */
    [APP_PDU_ERX_TX] = { .tx_func = CANIF_pdur_tx },

    /* Plain-frame routes - CANIF sends by PDU ID (its transmit table) and queues what the controller's
       mailboxes can't take at once */
    [APP_PDU_GKT_LED_TX]                                   = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_GKT_BACKLIGHT_TX]                             = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_TCU_GEAR_STATE_TX]                            = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_TCU_DYNAMICS_TX]                              = { .tx_func = CANIF_pdur_tx },

    /* MRA_CLUSTER - frames CarCluster sends on its second bus ([CAN2] in MRA_CLUSTER.h) also go out
       on the main bus here */
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_IGNITION]       = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_KEY_STATUS]     = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_DOOR_STATUS]    = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_RPM]            = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_SPEED]          = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_TRANS1]         = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_GEARBOX_ALIVE]  = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_DRIVE_MODE]     = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_COOLANT_TEMP]   = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_ABS]            = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_LIGHTS]         = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_LIGHTS2]        = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_BLINKERS]       = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_FUEL_LEVEL]     = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_TRACTION]       = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_AIRBAG]         = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_DISTRONIC]      = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_ENGINE_WARN]    = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_POWER_STEERING] = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_TPMS]           = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_ASSIST_ERRORS]  = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_SAFETY_ERRORS]  = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_BRAKE_FLUID]    = { .tx_func = CANIF_pdur_tx },
    [APP_PDU_MRA_TX_BASE + MRA_CLUSTER_MSG_STEERING_BTNS]  = { .tx_func = CANIF_pdur_tx },

    /* MQB cluster frames, disabled - remove the // to enable */
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_ENGINE_RPM]        = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_SPEED_ODOMETER]    = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_COOLANT_TEMP]      = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_OIL_TEMP]          = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_BOOST_PRESSURE]    = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_FUEL_LEVEL]        = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_GEAR_SELECTOR]     = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_GEAR_DISPLAY]      = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_START_STOP]        = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_LIGHTING]          = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_FOG_LIGHTS]        = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_DOOR_STATUS]       = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_AMBIENT_TEMP]      = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_BACKLIGHT]         = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_WASHER_FLUID]      = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_HANDBRAKE_BRAKE]   = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_ABS_ESP]           = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_WHEEL_SPEEDS]      = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_STEERING_ANGLE]    = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_EPS_WARNING]       = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_AIRBAG]            = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_SEATBELT]          = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_TPMS]              = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_BRAKE_PAD_WEAR]    = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_ACC]               = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_FRONT_ASSIST]      = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_LANE_ASSIST]       = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_FATIGUE]           = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_KEYLESS]           = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_NM_SYNC]           = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_GATEWAY_HEARTBEAT] = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_HVAC_TEMP]         = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_UNMAPPED]          = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_IGNITION]          = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_AUDIO_TRACK]       = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_NAV]               = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_PHONE_CALL]        = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_NEEDLE_SWEEP]      = { .tx_func = CANIF_pdur_tx },
    //[APP_PDU_MQB_TX_BASE + MQB_CLUSTER_MSG_TRIP_RESET]        = { .tx_func = CANIF_pdur_tx },
};

const u16_t pdur_num_routes_s = (u16_t)( sizeof( pdur_routing_table_s ) / sizeof( pdur_routing_table_s[0u] ) );

/***************************************************************************************************
**                              UDS_CLIENT                                                        **
***************************************************************************************************/
/* What to read or write, and when, is DID_POLL's and the layers above's to decide: each request names the function that
   is told its outcome. Every request asks DIAG_GW for the selected node's pair first, so it never interrupts a tester.
   P2/P2* placeholders until the node's own values are known: ISO 14229-2 defaults plus margin */
STATIC u8_t app_node_request_buffer_s[ APP_NODE_REQUEST_BUFFER_SIZE ];

/* A request that ends while CANTP is still sending it (a timeout) must not leave it sending from the request buffer */
STATIC void app_node_diag_cancel( UDS_CLIENT_route_id_t route_id )
{
    (void)route_id;

    CANTP_cancel_tp_tx_request( &app_cantp2_instance_s, APP_CANIF_PDU_HUB_TX );
}

const UDS_CLIENT_cfg_st app_uds_client_cfg_s =
{
    .route_id            = APP_PDU_NODE_DIAG,
    .num_nodes           = (u8_t)( APP_NODE_REQUEST_LAST_ID - APP_NODE_REQUEST_BASE_ID + 1u ),
    .tp_send_func_p      = PDUR_tx_data,
    .reserve_func_p      = DIAG_GW_local_reserve,
    .tp_cancel_func_p    = app_node_diag_cancel,
    .request_buffer_p    = app_node_request_buffer_s,
    .request_buffer_size = APP_NODE_REQUEST_BUFFER_SIZE,
    .p2_ms               = 150u,
    .p2_star_ms          = 5500u
};

/***************************************************************************************************
**                              MSG_SCHED (CAN sensor messages)                                   **
***************************************************************************************************/
STATIC void can_sensor_get_data( u8_t msg_idx, u8_t* buf_p, u8_t* len_p )
{
    const SENSOR_NET_sensor_data_st* db_p = SENSOR_NET_get_sensor_db();

    buf_p[0u] = (u8_t)( (u16_t)db_p[msg_idx].temperature_centidegC >> 8u );
    buf_p[1u] = (u8_t)(  db_p[msg_idx].temperature_centidegC        & 0xFFu );
    buf_p[2u] = (u8_t)( (u16_t)db_p[msg_idx].humidity_tenths_pct   >> 8u );
    buf_p[3u] = (u8_t)(  db_p[msg_idx].humidity_tenths_pct          & 0xFFu );
    buf_p[4u] = (u8_t)(  db_p[msg_idx].battery_voltage_mv           >> 8u );
    buf_p[5u] = (u8_t)(  db_p[msg_idx].battery_voltage_mv           & 0xFFu );
    buf_p[6u] = (u8_t)db_p[msg_idx].comms_lost;
    *len_p    = 7u;
}

/* MSG_SCHED sends with the PDUR id (APP_PDU_SENSOR_BASE + n), not the CAN id the route carries */
STATIC const MSG_SCHED_msg_cfg_st can_msg_table_s[] =
{
    { APP_PDU_SENSOR_BASE + 0u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 1u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 2u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 3u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 4u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 5u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 6u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 7u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 8u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 9u,  0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 10u, 0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
    { APP_PDU_SENSOR_BASE + 11u, 0u, 0u, MSG_SCHED_TX_ON_EVENT, can_sensor_get_data },
};

const MSG_SCHED_cfg_st msg_sched_cfg_s =
{
    .msg_table = can_msg_table_s,
    .num_msgs  = (u8_t)( sizeof( can_msg_table_s ) / sizeof( can_msg_table_s[0u] ) )
};

/****************************** END OF FILE *******************************************************/