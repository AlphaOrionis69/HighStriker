#ifndef GAME_TASK_H
#define GAME_TASK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GAME_TASK_PERIOD_MS     10U
#define B1_DEBOUNCE_PRESS_MS    50U
#define B1_DEBOUNCE_RELEASE_MS  50U

/* Set to 1 to emit a synthetic hit shortly after GUI_CMD_ARM_GO without HX711. */
#ifndef GAME_FAKE_HIT_TEST
#define GAME_FAKE_HIT_TEST      0
#endif

#define GAME_FAKE_HIT_DELAY_MS  300U
#define GAME_FAKE_HIT_PERCENT   85U
#define GAME_FAKE_HIT_LEVEL     8U
#define GAME_FAKE_HIT_RAW_PEAK  212500UL

void GameTask_Init(void);
void GameTask_Step(void);
bool B1_PollPressedEdge(uint32_t nowMs);

#ifdef __cplusplus
}
#endif

#endif /* GAME_TASK_H */
