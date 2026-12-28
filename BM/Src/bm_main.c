/*! \file
*               Author: mstewart
*   \brief      BM (Boot Manager) entry point
*
*/

/***************************************************************************************************
**                              Includes                                                          **
***************************************************************************************************/
#include "BM.h"
#include "CHKSUM.h"
#include "CLK_STM32F1.h"
#include "BOOT_HANDOFF.h"
#include "DATASET_config.h"
#include "MCU_JUMP_CORTEXM.h"
#include "CRYPTO.h"
#include "secure_boot_hmac_secret.h"
#include "secure_boot_public_key.h"

/***************************************************************************************************
**                              External Symbols from Linker                                     **
***************************************************************************************************/
/* See BM/linker_script/STM32F103C8_BM_flash.ld - absolute flash addresses BM validates but does
   not itself occupy any section in. */
extern u32_t __fbl_header_start__;
extern u32_t __fbl_code_start__;
extern u32_t __fbl_code_end__;
extern u32_t __app_header_start__;
extern u32_t __app_code_start__;
extern u32_t __app_code_end__;

/***************************************************************************************************
**                              CRC Configuration                                                **
***************************************************************************************************/
/* CRC32 IEEE 802.3 - must match app_crc_injector's default --crc-type crc32 (see
   BuildEnv/xBuildEnv/bin/app_crc_injector). STM32F103's hardware CRC only supports this
   polynomial - see CHKSUM.h's CHKSUM_hw_crc_config_st comment. */
STATIC const CHKSUM_hw_crc_config_st hw_crc_cfg_s =
{
   .width             = CHKSUM_HW_CRC_WIDTH_32BIT,
   .polynomial        = 0x04C11DB7UL,
   .seed              = 0xFFFFFFFFUL,
   .complement_result = TRUE,
};

STATIC void crc_init( void )
{
   CHKSUM_init_hw_crc( &hw_crc_cfg_s );
}

/***************************************************************************************************
**                              Clock Configuration                                              **
***************************************************************************************************/
/* Same profile as APP (see APP/Src/MAIN/main.c) - BM hands off to APP without APP redoing clock
   init on the fast path, so the two must agree on what SYSCLK already is. */
STATIC void clk_init( void )
{
   CLK_STM32F1_init( &CLK_STM32F1_hse8_72mhz );
}


/***************************************************************************************************
**                              Boot Manager Configuration                                       **
***************************************************************************************************/
STATIC const BM_config_st bm_config_s =
{
   /* Hardware initialisation */
   .clk_init_func_p  = clk_init,
   .wdg_init_func_p  = NULL_P,  /* APP controls the watchdog, matching AUTOCFG_HUB's BM convention */
   .wdg_kick_func_p  = NULL_P,
   .crc_init_func_p  = crc_init,

   /* CRC calculation */
   .crc_calculate_func_p = CHKSUM_calc_hw_crc32,

   /* Signature verification - CRYPTO supplies verifiers in this slot's shape. For ECDSA P-256 use
      CRYPTO_region_verify_ecdsa_p256_sha256 and change the key and sizes below to match */
   .signature_verify_func_p = CRYPTO_region_verify_hmac_sha256,

   /* Platform-specific jump function */
   .jump_to_address_func_p = MCU_JUMP_CORTEXM_to_address,

   /* Shared RAM interface */
   .shared_ram_init_func_p                   = BOOT_HANDOFF_init,
   .shared_ram_get_fbl_request_func_p        = BOOT_HANDOFF_get_fbl_request,
   .shared_ram_is_valid_func_p               = SHARED_RAM_is_valid,

   /* Dataset results */
   .shared_ram_set_dataset_valid_mask_func_p = BOOT_HANDOFF_set_dataset_valid_mask,

   /* Memory addresses from the linker script */
   .app_header_address      = (u32_t)&__app_header_start__,
   .app_code_start_address  = (u32_t)&__app_code_start__,
   .app_code_end_address    = (u32_t)&__app_code_end__,
   .app_presence_pattern    = HEADER_PRESENCE_PATTERN,

   /* FBL memory addresses - FBL carries its own header (see FBL/linker_script/
      STM32F103C8_FBL_flash.ld), validated the same way APP is before BM_jump_to_fbl() jumps */
   .fbl_header_address      = (u32_t)&__fbl_header_start__,
   .fbl_code_start_address  = (u32_t)&__fbl_code_start__,
   .fbl_code_end_address    = (u32_t)&__fbl_code_end__,

   /* Dataset table - the one every image shares (DATASET_config.h): BM_run() validates each dataset on every boot and records the result
      in shared RAM (BOOT_HANDOFF_get_dataset_valid_mask()) - informational only, never a reason not to boot */
   .dataset_table_p    = dataset_table_g,
   .dataset_table_size = (u8_t)DATASET_COUNT,

   /* Signature configuration - see secure_boot_hmac_secret.h before touching this */
   .firmware_public_key_p    = FIRMWARE_HMAC_SECRET,
   .firmware_public_key_size = FIRMWARE_HMAC_SECRET_SIZE,
   .app_signature_size       = CRYPTO_HMAC_SHA256_SIZE,

   /* Feature flags - FIRMWARE_HMAC_SECRET is now a real generated secret (see
      secure_boot_hmac_secret.h), so both checks are live. Every APP build must be signed with
      app_signer --algorithm=hmac-sha256 with the same secret BM was built with (see HMAC_SECRET_PATH
      in rules.mk - DEV_KEY=y for the dummy, otherwise the HMAC_SECRET environment variable), or BM_run() goes to FBL
      rather than jumping to an unsigned/wrongly-signed image. */
   .crc_enabled             = TRUE,
   .signature_enabled       = TRUE,
   .bypass_validity_checks  = FALSE,
};

/***************************************************************************************************
**                              Entry Point                                                      **
***************************************************************************************************/
/* Same split as APP/Src/MAIN/main.c's app_main()/main() - the vector table, Reset_Handler
   (.data/.bss init), SystemInit() and the call into this function all come from
   startup_stm32f10x_md.c (BM_C_SRCS in BM/Makefile), unmodified, exactly as APP uses it. BM no
   longer overrides any of that itself, so both partitions boot through the identical startup
   flow - see BM/Makefile's BM_C_SRCS comment for what that flow does to BM specifically. */
extern u32_t __isr_vector_start;   /* Linker symbol - BM/linker_script/STM32F103C8_BM_flash.ld */

void bm_main( void )
{
   MCU_JUMP_CORTEXM_set_vector_table( (u32_t)&__isr_vector_start );

   BM_init( &bm_config_s );
   BM_run();
}

void main( void )
{
   bm_main();
}

/****************************** END OF FILE *******************************************************/
