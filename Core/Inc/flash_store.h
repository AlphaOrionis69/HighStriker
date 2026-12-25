#ifndef FLASH_STORE_H
#define FLASH_STORE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FLASH_STORE_SECTOR_ADDR  0x081E0000UL
#define FLASH_STORE_SECTOR_SIZE  (128UL * 1024UL)
#define FLASH_STORE_MAGIC        0x48535432UL /* "HST2" */
#define FLASH_STORE_MAX_SCORE    100U

uint16_t FlashStore_LoadHighScore(void);
bool FlashStore_SaveHighScore(uint16_t highScore);

#ifdef __cplusplus
}
#endif

#endif /* FLASH_STORE_H */
