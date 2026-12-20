#include "game_task.h"
#include "game_bridge.h"
#include "hx711.h"
#include "main.h"
#include "cmsis_os.h"

static bool s_isArmed = false;
static bool s_hitAccepted = false;

static bool s_b1StablePressed = false;
static bool s_b1LastRawPressed = false;
static uint32_t s_b1DebounceStartMs = 0U;

#if GAME_FAKE_HIT_TEST
static uint32_t s_fakeArmedStartMs = 0U;
#endif

static void GameTask_SendEvent(GameEventType_t type,
                               uint8_t percent,
                               uint8_t level,
                               uint32_t rawPeak)
{
  GameEvent_t evt;

  if (gameToGuiQueueHandle == NULL)
  {
    return;
  }

  evt.type = (uint8_t)type;
  evt.percent = percent;
  evt.level = level;
  evt.reserved = 0U;
  evt.rawPeak = rawPeak;

  (void)osMessageQueuePut(gameToGuiQueueHandle, &evt, 0U, 0U);
}

static void GameTask_DrainCommands(uint32_t nowMs)
{
  uint8_t cmd = 0U;
  uint32_t count;

  if (guiToGameQueueHandle == NULL)
  {
    return;
  }

  for (count = 0U; count < GUI_TO_GAME_QUEUE_LEN; count++)
  {
    if (osMessageQueueGet(guiToGameQueueHandle, &cmd, NULL, 0U) != osOK)
    {
      break;
    }

    if (cmd == (uint8_t)GUI_CMD_ARM_GO)
    {
      s_isArmed = true;
      s_hitAccepted = false;
      HX711_CaptureReset();
#if GAME_FAKE_HIT_TEST
      s_fakeArmedStartMs = nowMs;
#else
      (void)nowMs;
#endif
    }
    else if (cmd == (uint8_t)GUI_CMD_DISARM)
    {
      s_isArmed = false;
      s_hitAccepted = false;
      HX711_CaptureReset();
    }
  }
}

void GameTask_Init(void)
{
  bool initialPressed = (HAL_GPIO_ReadPin(B1_BTN_GPIO_Port, B1_BTN_Pin) == GPIO_PIN_SET);

  s_isArmed = false;
  s_hitAccepted = false;

  s_b1StablePressed = initialPressed;
  s_b1LastRawPressed = initialPressed;
  s_b1DebounceStartMs = HAL_GetTick();

#if GAME_FAKE_HIT_TEST
  s_fakeArmedStartMs = 0U;
#endif

  HX711_Init();
}

bool B1_PollPressedEdge(uint32_t nowMs)
{
  bool rawPressed = (HAL_GPIO_ReadPin(B1_BTN_GPIO_Port, B1_BTN_Pin) == GPIO_PIN_SET);

  if (rawPressed != s_b1LastRawPressed)
  {
    s_b1LastRawPressed = rawPressed;
    s_b1DebounceStartMs = nowMs;
    return false;
  }

  if (rawPressed != s_b1StablePressed)
  {
    uint32_t requiredMs = rawPressed ? B1_DEBOUNCE_PRESS_MS : B1_DEBOUNCE_RELEASE_MS;
    if ((nowMs - s_b1DebounceStartMs) >= requiredMs)
    {
      s_b1StablePressed = rawPressed;
      return rawPressed;
    }
  }

  return false;
}

void GameTask_Step(void)
{
  uint32_t nowMs = HAL_GetTick();

  GameTask_DrainCommands(nowMs);

  if (B1_PollPressedEdge(nowMs))
  {
    HX711_CaptureReset();
    GameTask_SendEvent(GAME_EVT_RESET_TURN, 0U, 0U, 0U);
  }

#if GAME_FAKE_HIT_TEST
  if (s_isArmed && !s_hitAccepted)
  {
    if ((nowMs - s_fakeArmedStartMs) >= GAME_FAKE_HIT_DELAY_MS)
    {
      s_hitAccepted = true;
      s_isArmed = false;
      GameTask_SendEvent(GAME_EVT_HIT,
                         GAME_FAKE_HIT_PERCENT,
                         GAME_FAKE_HIT_LEVEL,
                         GAME_FAKE_HIT_RAW_PEAK);
    }
  }
#else
  if (!HX711_IsTareDone())
  {
    if (HX711_IsReady())
    {
      (void)HX711_TareStep();
    }
  }
  else if (s_isArmed && !s_hitAccepted && HX711_IsReady())
  {
    HX711_HitResult_t hit;
    if (HX711_CaptureStep(nowMs, &hit))
    {
      s_hitAccepted = true;
      s_isArmed = false;
      GameTask_SendEvent(GAME_EVT_HIT, hit.percent, hit.level, hit.rawPeak);
    }
  }
#endif
}
