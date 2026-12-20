#include "flash_store.h"
#include "stm32f4xx_hal.h"

typedef struct
{
  uint32_t magic;
  uint16_t highScore;
  uint16_t invertedScore;
} FlashStoreRecord_t;

_Static_assert(sizeof(FlashStoreRecord_t) == 8U, "FlashStoreRecord_t must be 8 bytes");

static bool FlashStore_ReadValidRecord(uint16_t *outScore)
{
  const volatile FlashStoreRecord_t *record =
      (const volatile FlashStoreRecord_t *)FLASH_STORE_SECTOR_ADDR;

  uint32_t magic = record->magic;
  uint16_t score = record->highScore;
  uint16_t inv = record->invertedScore;

  if (magic != FLASH_STORE_MAGIC)
  {
    return false;
  }

  if (score > FLASH_STORE_MAX_SCORE)
  {
    return false;
  }

  if (inv != (uint16_t)(~score))
  {
    return false;
  }

  if (outScore != NULL)
  {
    *outScore = score;
  }
  return true;
}

uint16_t FlashStore_LoadHighScore(void)
{
  uint16_t score = 0U;
  if (FlashStore_ReadValidRecord(&score))
  {
    return score;
  }
  return 0U;
}

bool FlashStore_SaveHighScore(uint16_t highScore)
{
  uint16_t currentScore = 0U;
  FLASH_EraseInitTypeDef eraseInit = {0};
  uint32_t sectorError = 0U;
  HAL_StatusTypeDef status;
  uint32_t payloadWord;
  uint16_t clampedScore = (highScore > FLASH_STORE_MAX_SCORE) ? FLASH_STORE_MAX_SCORE : highScore;

  /* Skip redundant erase/write when the exact valid record is already stored. */
  if (FlashStore_ReadValidRecord(&currentScore) && (currentScore == clampedScore))
  {
    return true;
  }

  payloadWord = (uint32_t)clampedScore | ((uint32_t)((uint16_t)(~clampedScore)) << 16U);

  status = HAL_FLASH_Unlock();
  if (status != HAL_OK)
  {
    return false;
  }

  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP |
                         FLASH_FLAG_OPERR |
                         FLASH_FLAG_WRPERR |
                         FLASH_FLAG_PGAERR |
                         FLASH_FLAG_PGPERR |
                         FLASH_FLAG_PGSERR);

  eraseInit.TypeErase = FLASH_TYPEERASE_SECTORS;
  eraseInit.Banks = FLASH_BANK_2;
  eraseInit.Sector = FLASH_SECTOR_23;
  eraseInit.NbSectors = 1U;
  eraseInit.VoltageRange = FLASH_VOLTAGE_RANGE_3;

  status = HAL_FLASHEx_Erase(&eraseInit, &sectorError);
  if ((status != HAL_OK) || (sectorError != 0xFFFFFFFFU))
  {
    (void)HAL_FLASH_Lock();
    return false;
  }

  status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,
                             FLASH_STORE_SECTOR_ADDR,
                             FLASH_STORE_MAGIC);
  if (status != HAL_OK)
  {
    (void)HAL_FLASH_Lock();
    return false;
  }

  status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,
                             FLASH_STORE_SECTOR_ADDR + 4UL,
                             payloadWord);
  if (status != HAL_OK)
  {
    (void)HAL_FLASH_Lock();
    return false;
  }

  if (HAL_FLASH_Lock() != HAL_OK)
  {
    return false;
  }

  return FlashStore_ReadValidRecord(&currentScore) && (currentScore == clampedScore);
}
