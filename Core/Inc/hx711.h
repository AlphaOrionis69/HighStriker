#ifndef HX711_H
#define HX711_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* HX711 gain selection (extra SCK pulses after 24 data bits) */
#define HX711_GAIN_128_PULSES       1U  /* Channel A, gain 128 */
#define HX711_GAIN_32_PULSES        2U  /* Channel B, gain 32  */
#define HX711_GAIN_64_PULSES        3U  /* Channel A, gain 64  */
#define HX711_DEFAULT_GAIN_PULSES   HX711_GAIN_128_PULSES

/* Bit-bang timing (SCK high must remain strictly below 60 us) */
#define HX711_SCK_PULSE_US          1U

/* Open-circuit / saturation limits for signed 24-bit HX711 output */
#define HX711_RAW_SAT_POS           8388607L
#define HX711_RAW_SAT_NEG           (-8388608L)

/* Tare sampling configuration */
#define HX711_TARE_SAMPLES          10U

/* Impulse/peak capture and linear score mapping parameters */
#define HX711_PEAK_WINDOW_MS        200U
#define HX711_LOCKOUT_MS            1000U
#define HX711_SCORE_THRESHOLD_RAW   50000UL   /* Ignore deltas below 50000 raw counts */
#define HX711_SCORE_FULL_SCALE_RAW  1000000UL  /* Tunable full-scale raw delta for 20kg cell (100%) */
#define HX711_SCORE_LOG_CURVE       10.0f     /* Tunable logarithmic curvature (> 0.0f) */
#define HX711_MAX_PERCENT           100U

typedef struct
{
  uint32_t rawPeak;
  uint8_t percent;
} HX711_HitResult_t;

void HX711_Init(void);
bool HX711_IsReady(void);
bool HX711_IsSampleValid(int32_t raw);
bool HX711_ReadRaw(int32_t *outRaw);

void HX711_StartTare(void);
bool HX711_TareStep(void);
bool HX711_IsTareDone(void);
int32_t HX711_GetTareOffset(void);
void HX711_SetTareOffset(int32_t offset);

uint32_t HX711_ComputeAbsDelta(int32_t raw);
bool HX711_MapDeltaToScore(uint32_t rawDelta, uint8_t *outPercent);

void HX711_CaptureReset(void);
bool HX711_CaptureStep(uint32_t nowMs, HX711_HitResult_t *outHit);
bool HX711_IsCapturing(void);
int32_t HX711_GetLastRaw(void);
uint32_t HX711_GetLastDelta(void);

#ifdef __cplusplus
}
#endif

#endif /* HX711_H */
