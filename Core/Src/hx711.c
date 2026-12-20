#include "hx711.h"
#include "main.h"

typedef enum
{
  HX711_CAP_IDLE = 0,
  HX711_CAP_WINDOW = 1,
  HX711_CAP_LOCKOUT = 2
} HX711_CaptureState_t;

static uint8_t s_gainPulses = HX711_DEFAULT_GAIN_PULSES;
static uint32_t s_cyclesPerUs = 168U;

static int32_t s_tareOffset = 0;
static int64_t s_tareAccum = 0;
static uint32_t s_tareCount = 0U;
static bool s_tareDone = false;

static HX711_CaptureState_t s_capState = HX711_CAP_IDLE;
static uint32_t s_windowStartTick = 0U;
static uint32_t s_lockoutStartTick = 0U;
static uint32_t s_peakDelta = 0U;

static int32_t s_lastRaw = 0;
static uint32_t s_lastDelta = 0U;

static void HX711_EnableDwt(void)
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  s_cyclesPerUs = SystemCoreClock / 1000000UL;
  if (s_cyclesPerUs == 0U)
  {
    s_cyclesPerUs = 1U;
  }
}

static void HX711_DelayUs(uint32_t us)
{
  uint32_t start = DWT->CYCCNT;
  uint32_t ticks = us * s_cyclesPerUs;

  while ((DWT->CYCCNT - start) < ticks)
  {
    /* busy-wait for ~us microseconds */
  }
}

static uint8_t HX711_PulseAndReadBit(void)
{
  uint32_t primask;
  GPIO_PinState bitState;

  /* Keep each SCK high pulse atomic so preemption cannot exceed 60 us (power-down). */
  primask = __get_PRIMASK();
  __disable_irq();

  HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_SET);
  HX711_DelayUs(HX711_SCK_PULSE_US);
  bitState = HAL_GPIO_ReadPin(HX711_DOUT_GPIO_Port, HX711_DOUT_Pin);
  HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);

  __set_PRIMASK(primask);

  HX711_DelayUs(HX711_SCK_PULSE_US);

  return (bitState == GPIO_PIN_SET) ? 1U : 0U;
}

static void HX711_SendGainPulse(void)
{
  uint32_t primask;

  primask = __get_PRIMASK();
  __disable_irq();

  HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_SET);
  HX711_DelayUs(HX711_SCK_PULSE_US);
  HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);

  __set_PRIMASK(primask);

  HX711_DelayUs(HX711_SCK_PULSE_US);
}

void HX711_Init(void)
{
  HX711_EnableDwt();
  HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);

  s_gainPulses = HX711_DEFAULT_GAIN_PULSES;
  s_lastRaw = 0;
  s_lastDelta = 0U;

  HX711_StartTare();
  HX711_CaptureReset();
}

bool HX711_IsReady(void)
{
  return (HAL_GPIO_ReadPin(HX711_DOUT_GPIO_Port, HX711_DOUT_Pin) == GPIO_PIN_RESET);
}

bool HX711_IsSampleValid(int32_t raw)
{
  if ((raw == 0) || (raw == -1))
  {
    return false;
  }

  if ((raw >= HX711_RAW_SAT_POS) || (raw <= HX711_RAW_SAT_NEG))
  {
    return false;
  }

  return true;
}

bool HX711_ReadRaw(int32_t *outRaw)
{
  uint32_t raw = 0U;
  uint8_t i;
  int32_t signedRaw;

  if ((outRaw == NULL) || !HX711_IsReady())
  {
    return false;
  }

  for (i = 0U; i < 24U; i++)
  {
    raw = (raw << 1U) | HX711_PulseAndReadBit();
  }

  for (i = 0U; i < s_gainPulses; i++)
  {
    HX711_SendGainPulse();
  }

  /* Sign-extend 24-bit two's complement value to 32-bit signed integer. */
  if ((raw & 0x00800000UL) != 0UL)
  {
    raw |= 0xFF000000UL;
  }

  signedRaw = (int32_t)raw;
  if (!HX711_IsSampleValid(signedRaw))
  {
    return false;
  }

  s_lastRaw = signedRaw;
  *outRaw = signedRaw;
  return true;
}

void HX711_StartTare(void)
{
  s_tareAccum = 0;
  s_tareCount = 0U;
  s_tareDone = false;
}

bool HX711_TareStep(void)
{
  int32_t sample = 0;

  if (s_tareDone)
  {
    return true;
  }

  if (!HX711_ReadRaw(&sample))
  {
    return false;
  }

  s_tareAccum += (int64_t)sample;
  s_tareCount++;

  if (s_tareCount >= HX711_TARE_SAMPLES)
  {
    s_tareOffset = (int32_t)(s_tareAccum / (int64_t)s_tareCount);
    s_tareDone = true;
    return true;
  }

  return false;
}

bool HX711_IsTareDone(void)
{
  return s_tareDone;
}

int32_t HX711_GetTareOffset(void)
{
  return s_tareOffset;
}

void HX711_SetTareOffset(int32_t offset)
{
  s_tareOffset = offset;
  s_tareDone = true;
}

uint32_t HX711_ComputeAbsDelta(int32_t raw)
{
  int64_t diff = (int64_t)raw - (int64_t)s_tareOffset;
  if (diff < 0)
  {
    diff = -diff;
  }
  return (uint32_t)diff;
}

bool HX711_MapDeltaToScore(uint32_t rawDelta, uint8_t *outPercent, uint8_t *outLevel)
{
  uint8_t percent;
  uint8_t level;

  if (rawDelta < HX711_SCORE_THRESHOLD_RAW)
  {
    if (outPercent != NULL)
    {
      *outPercent = 0U;
    }
    if (outLevel != NULL)
    {
      *outLevel = 0U;
    }
    return false;
  }

  if (rawDelta >= HX711_SCORE_FULL_SCALE_RAW)
  {
    percent = HX711_MAX_PERCENT;
  }
  else
  {
    uint64_t scaled = ((uint64_t)rawDelta * (uint64_t)HX711_MAX_PERCENT) /
                      (uint64_t)HX711_SCORE_FULL_SCALE_RAW;
    percent = (scaled > HX711_MAX_PERCENT) ? HX711_MAX_PERCENT : (uint8_t)scaled;
  }

  level = (uint8_t)(percent / 10U);
  if (level > HX711_MAX_LEVEL)
  {
    level = HX711_MAX_LEVEL;
  }

  if (outPercent != NULL)
  {
    *outPercent = percent;
  }
  if (outLevel != NULL)
  {
    *outLevel = level;
  }

  return true;
}

void HX711_CaptureReset(void)
{
  s_capState = HX711_CAP_IDLE;
  s_windowStartTick = 0U;
  s_lockoutStartTick = 0U;
  s_peakDelta = 0U;
}

bool HX711_CaptureStep(uint32_t nowMs, HX711_HitResult_t *outHit)
{
  int32_t sample = 0;

  if (s_capState == HX711_CAP_LOCKOUT)
  {
    if ((nowMs - s_lockoutStartTick) >= HX711_LOCKOUT_MS)
    {
      s_capState = HX711_CAP_IDLE;
      s_peakDelta = 0U;
    }
    return false;
  }

  if (HX711_ReadRaw(&sample))
  {
    uint32_t delta = HX711_ComputeAbsDelta(sample);
    s_lastDelta = delta;

    if (s_capState == HX711_CAP_IDLE)
    {
      if (delta >= HX711_SCORE_THRESHOLD_RAW)
      {
        s_capState = HX711_CAP_WINDOW;
        s_windowStartTick = nowMs;
        s_peakDelta = delta;
      }
    }
    else if (s_capState == HX711_CAP_WINDOW)
    {
      if (delta > s_peakDelta)
      {
        s_peakDelta = delta;
      }
    }
  }

  if ((s_capState == HX711_CAP_WINDOW) &&
      ((nowMs - s_windowStartTick) >= HX711_PEAK_WINDOW_MS))
  {
    uint8_t percent = 0U;
    uint8_t level = 0U;
    bool valid = HX711_MapDeltaToScore(s_peakDelta, &percent, &level);

    if (valid && (outHit != NULL))
    {
      outHit->rawPeak = s_peakDelta;
      outHit->percent = percent;
      outHit->level = level;
    }

    s_lockoutStartTick = nowMs;
    s_capState = HX711_CAP_LOCKOUT;
    s_peakDelta = 0U;

    return valid;
  }

  return false;
}

bool HX711_IsCapturing(void)
{
  return (s_capState == HX711_CAP_WINDOW);
}

int32_t HX711_GetLastRaw(void)
{
  return s_lastRaw;
}

uint32_t HX711_GetLastDelta(void)
{
  return s_lastDelta;
}
