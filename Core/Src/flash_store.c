#include "flash_store.h"
#include "stm32f4xx_hal.h"

#define FLASH_STORE_SLOT_SIZE    8UL
#define FLASH_STORE_SLOT_COUNT   (FLASH_STORE_SECTOR_SIZE / FLASH_STORE_SLOT_SIZE)
#define FLASH_STORE_ERASED_WORD  0xFFFFFFFFUL

typedef struct
{
  uint32_t payload;
  uint32_t magic;
} FlashStoreRecord_t;

_Static_assert(sizeof(FlashStoreRecord_t) == FLASH_STORE_SLOT_SIZE,
               "FlashStoreRecord_t must be 8 bytes");
_Static_assert((FLASH_STORE_SECTOR_SIZE % FLASH_STORE_SLOT_SIZE) == 0U,
               "FLASH_STORE_SECTOR_SIZE must be a multiple of slot size");

static uint32_t FlashStore_SlotAddr(uint32_t slotIndex)
{
  return FLASH_STORE_SECTOR_ADDR + (slotIndex * FLASH_STORE_SLOT_SIZE);
}

static bool FlashStore_IsSlotErased(uint32_t word0, uint32_t word1)
{
  return (word0 == FLASH_STORE_ERASED_WORD) && (word1 == FLASH_STORE_ERASED_WORD);
}

static bool FlashStore_DecodeSlot(uint32_t word0, uint32_t word1, uint16_t *outScore)
{
  uint16_t score = (uint16_t)(word0 & 0xFFFFUL);
  uint16_t inv = (uint16_t)(word0 >> 16U);

  if (word1 != FLASH_STORE_MAGIC)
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

static void FlashStore_ScanLog(bool *outHasValid,
                               uint16_t *outLastValidScore,
                               uint32_t *outNextFreeSlot,
                               bool *outSlot0Erased)
{
  bool hasValid = false;
  uint16_t lastValidScore = 0U;
  uint32_t nextFreeSlot = FLASH_STORE_SLOT_COUNT;
  bool slot0Erased = false;
  uint32_t i;

  for (i = 0U; i < FLASH_STORE_SLOT_COUNT; i++)
  {
    const volatile FlashStoreRecord_t *slot =
        (const volatile FlashStoreRecord_t *)FlashStore_SlotAddr(i);
    uint32_t word0 = slot->payload;
    uint32_t word1 = slot->magic;
    bool erased = FlashStore_IsSlotErased(word0, word1);

    if (i == 0U)
    {
      slot0Erased = erased;
    }

    if (erased)
    {
      nextFreeSlot = i;
      break;
    }

    if (FlashStore_DecodeSlot(word0, word1, &lastValidScore))
    {
      hasValid = true;
    }
  }

  if (outHasValid != NULL)
  {
    *outHasValid = hasValid;
  }
  if (outLastValidScore != NULL)
  {
    *outLastValidScore = lastValidScore;
  }
  if (outNextFreeSlot != NULL)
  {
    *outNextFreeSlot = nextFreeSlot;
  }
  if (outSlot0Erased != NULL)
  {
    *outSlot0Erased = slot0Erased;
  }
}

uint16_t FlashStore_LoadHighScore(void)
{
  bool hasValid = false;
  uint16_t lastValidScore = 0U;

  FlashStore_ScanLog(&hasValid, &lastValidScore, NULL, NULL);
  return hasValid ? lastValidScore : 0U;
}

bool FlashStore_SaveHighScore(uint16_t highScore)
{
  bool hasValid = false;
  uint16_t lastValidScore = 0U;
  uint32_t nextFreeSlot = FLASH_STORE_SLOT_COUNT;
  bool slot0Erased = false;
  bool needErase;
  uint32_t targetSlot;
  uint32_t targetAddr;
  uint32_t payloadWord;
  HAL_StatusTypeDef status;
  const volatile FlashStoreRecord_t *written;

  if (highScore > FLASH_STORE_MAX_SCORE)
  {
    return false;
  }

  FlashStore_ScanLog(&hasValid, &lastValidScore, &nextFreeSlot, &slot0Erased);

  needErase = ((!hasValid) && (!slot0Erased)) || (nextFreeSlot >= FLASH_STORE_SLOT_COUNT);
  if ((!needErase) && hasValid && (lastValidScore == highScore))
  {
    return true;
  }

  targetSlot = needErase ? 0U : nextFreeSlot;
  targetAddr = FlashStore_SlotAddr(targetSlot);
  payloadWord = (uint32_t)highScore | ((uint32_t)((uint16_t)(~highScore)) << 16U);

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

  if (needErase)
  {
    FLASH_EraseInitTypeDef eraseInit = {0};
    uint32_t sectorError = 0U;

    eraseInit.TypeErase = FLASH_TYPEERASE_SECTORS;
    eraseInit.Banks = FLASH_BANK_2;
    eraseInit.Sector = FLASH_SECTOR_23;
    eraseInit.NbSectors = 1U;
    eraseInit.VoltageRange = FLASH_VOLTAGE_RANGE_3;

    status = HAL_FLASHEx_Erase(&eraseInit, &sectorError);
    if ((status != HAL_OK) || (sectorError != FLASH_STORE_ERASED_WORD))
    {
      (void)HAL_FLASH_Lock();
      return false;
    }
  }

  /* Write payload word first, then magic commit marker last for power-loss safety. */
  status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,
                             targetAddr,
                             payloadWord);
  if (status != HAL_OK)
  {
    (void)HAL_FLASH_Lock();
    return false;
  }

  status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,
                             targetAddr + 4UL,
                             FLASH_STORE_MAGIC);
  if (status != HAL_OK)
  {
    (void)HAL_FLASH_Lock();
    return false;
  }

  if (HAL_FLASH_Lock() != HAL_OK)
  {
    return false;
  }
  /* guarding for some weird edge cases relating to cache (ART Data Cache)*/
  __HAL_FLASH_DATA_CACHE_DISABLE();
  __HAL_FLASH_DATA_CACHE_RESET();
  __HAL_FLASH_DATA_CACHE_ENABLE();
  written = (const volatile FlashStoreRecord_t *)targetAddr;
  return (written->payload == payloadWord) && (written->magic == FLASH_STORE_MAGIC);
}
