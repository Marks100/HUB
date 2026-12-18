/* The CRYPTO configuration of the software tests' security model (TMD_SEC): the keys it can answer a seed with, AES-128 CMAC from BearSSL
   and HMAC-SHA-256 from the facade's own SHA-256. Everything else is compiled out. It is not the firmware's: the ECU does not link CRYPTO. */
#ifndef CRYPTO_CONFIG_H
#define CRYPTO_CONFIG_H

#define CRYPTO_CFG_SHA256                 ( CRYPTO_BACKEND_SHA256_CUSTOM )
#define CRYPTO_CFG_HMAC_SHA256            ( CRYPTO_BACKEND_SHA256_CUSTOM )
#define CRYPTO_CFG_AES128_CMAC            ( CRYPTO_BACKEND_BEARSSL )

#endif /* CRYPTO_CONFIG_H */