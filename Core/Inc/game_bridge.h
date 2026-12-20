#ifndef GAME_BRIDGE_H
#define GAME_BRIDGE_H

#include <stdint.h>

#ifndef SIMULATOR
#include "cmsis_os.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define GAME_TO_GUI_QUEUE_LEN  8U
#define GUI_TO_GAME_QUEUE_LEN  4U

typedef enum
{
  GAME_EVT_HIT = 0,
  GAME_EVT_RESET_TURN = 1,
  GAME_EVT_HIGH_SCORE = 2
} GameEventType_t;

typedef enum
{
  GUI_CMD_DISARM = 0,
  GUI_CMD_ARM_GO = 1
} GuiCommand_t;

typedef struct
{
  uint8_t type;       /* GameEventType_t */
  uint8_t percent;    /* Score percentage (0..100) */
  uint8_t level;      /* Bar level (0..10) */
  uint8_t reserved;   /* Reserved for alignment / future use */
  uint32_t rawPeak;   /* Raw peak delta from HX711 */
} GameEvent_t;

#if defined(__cplusplus)
static_assert(sizeof(GameEvent_t) == 8U, "GameEvent_t must be 8 bytes");
#else
_Static_assert(sizeof(GameEvent_t) == 8U, "GameEvent_t must be 8 bytes");
#endif

#ifndef SIMULATOR
extern osMessageQueueId_t gameToGuiQueueHandle;
extern osMessageQueueId_t guiToGameQueueHandle;
#endif

#ifdef __cplusplus
}
#endif

#endif /* GAME_BRIDGE_H */
