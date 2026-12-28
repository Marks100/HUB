/*! \file
*               Author: mstewart
*   \brief      BM CRYPTO configuration - only what an 8 KB bootloader region can afford.
*               Included by CRYPTO.h, which has already defined the CRYPTO_BACKEND_xxx ids.
*/
#ifndef CRYPTO_CONFIG_H
#define CRYPTO_CONFIG_H

/* Live: HMAC-SHA256 signature check */
#define CRYPTO_CFG_HMAC_SHA256           ( CRYPTO_BACKEND_SHA256_CUSTOM )

/* For CRYPTO_region_verify_ecdsa_p256_sha256, not yet assigned to .signature_verify in bm_main.c.
   Costs no flash until it is */
#define CRYPTO_CFG_SHA256                ( CRYPTO_BACKEND_SHA256_CUSTOM )
#define CRYPTO_CFG_ECDSA_P256_VERIFY     ( CRYPTO_BACKEND_MICRO_ECC )

/* Anything not listed is compiled out (its functions return CRYPTO_RESULT_ERR_NOT_SUPPORTED, no library is
   linked): Ed25519 verify, ~16.6 KB alone, and everything that needs BearSSL */

#endif /* CRYPTO_CONFIG_H multiple inclusion guard */

/****************************** END OF FILE *******************************************************/
