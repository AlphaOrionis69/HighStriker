# High Striker — Implementation Plan (STM32F429I-DISCO)

## Hardware & Base Config (Verified)
- **Board:** STM32F429I-DISCO (`Template.ioc`; base template builds and renders on physical LCD)
- **Simulator:** Linux TouchGFX simulator builds and runs; `Screen1` renders and clicking `startButton` switches to `Screen2`
- **Pins:**
  - `HX711_DOUT` = `PD6` (`GPIO_Input`, No Pull) — unassigned in `Template.ioc`; verify on board that PCB `LTDC_B2` does not interfere
  - `HX711_SCK` = `PD7` (`GPIO_Output`, Push-Pull, Initial Low, No Pull, Medium)
  - `B1_BTN` = `PA0` (`GPIO_Input`, active-high polling, no EXTI)
- **HX711 wiring:** `VCC` → `3V` (3.3V), `GND` → `GND`, `B+`/`B-` unused
- **FreeRTOS:** `CMSIS_V2`, 2 default tasks only (`defaultTask` with `Default` code-gen option, target stack `2048` bytes + existing `TouchGFX` task)
- **GUI (TouchGFX Designer):** 2 screens using solid `Box` placeholders (swappable with `Image` later):
  - `Screen1`: `bgScreen1`, `startButton` (`ButtonWithLabel` → `Screen2`, no transition)
  - `Screen2`: `bgScreen2`, `highScoreText` (`Wildcard 1`, buffer 8, `Auto-size` off), `barContainer` (child `Box`es: `barTrack`, `barFill`), `scoreText` (`Wildcard 1`, buffer 8), `statusText` (`Auto-size` off, `Center`, 7 `STATUS_*` typed texts: `IDLE`, `READY`, `SET`, `GO`, `BAD`, `GREAT`, `EXCELLENT`) — leave any optional static `titleText` intact

## Rules for Coding Agent
- **Scope:** Execute **ONLY ONE phase** per session. Do NOT jump ahead to later phases.
- **Read-only / protected paths:** NEVER manually edit `Template.ioc`, `Drivers/`, `Middlewares/`, `TouchGFX/generated/`, `STM32F429XX_FLASH.ld`, or `touchgfx_cmake.cmake`. Keep edits inside `USER CODE` blocks (`Core/Src/freertos.c`, `Core/Src/main.c` if needed), new files in `Core/Inc` & `Core/Src`, root `CMakeLists.txt` (for adding new `.c` files), or user files in `TouchGFX/gui/`.
- **CMake registration:** Register any new `Core/Src/*.c` files in **root `CMakeLists.txt`** — NEVER in `touchgfx_cmake.cmake`.
- **TouchGFX init protection:** Do NOT remove `MX_TouchGFX_Init()`, SDRAM init, or `ili9341_drv` init in `Core/Src/main.c` (`USER CODE` blocks).
- **Exclude refs:** Do NOT touch or compile anything inside `ref/` (if present).
- **Simulator safety:** Guard all FreeRTOS / HAL / `game_bridge.h` calls in `Model.cpp` with `#ifndef SIMULATOR`.
- **Quota & build rule:**
  - Run `cmake --build --preset Debug` **AT MOST ONCE** per session.
  - In **Phase 4 only**, also run `make -C TouchGFX -f simulator/gcc/Makefile user_cflags="-Wno-format-truncation"` **AT MOST ONCE** (do not manually edit `generated/`, `Makefile`, or `Middlewares/`).
  - **NO fix-and-rebuild retry loops.** If a build fails, stop immediately, report exact compiler error lines + likely fix, and wait for user confirmation.
- **No flashing / no hardware claims:** Do NOT run `openocd`, flash, or reset the board, and do NOT mark `*(Manual)*` items `[x]`.
- **Progress tracking:** Mark `- [x]` ONLY for items verified by code inspection or build output, and always update `## Handoff Notes` before finishing.

---

## Phase 1: Contract, Queues & High-Score Flash
- [x] Verify `defaultTask_attributes.stack_size` in `Core/Src/freertos.c` resolves to `2048` bytes (`512 * 4` or `2048`). Report if mismatch instead of editing `Template.ioc`.
- [x] Create `Core/Inc/game_bridge.h` with `extern "C"` guards, `GameEventType_t` (`GAME_EVT_HIT`, `GAME_EVT_RESET_TURN`, `GAME_EVT_HIGH_SCORE`), fixed-size `GameEvent_t` (8 bytes), and `GuiCommand_t` (`GUI_CMD_DISARM`, `GUI_CMD_ARM_GO`).
- [x] Verify or initialize `gameToGuiQueue` (len 8, item `sizeof(GameEvent_t)`) and `guiToGameQueue` (len 4, item `sizeof(uint8_t)`) inside `USER CODE RTOS_QUEUES` in `Core/Src/freertos.c` before tasks start (`CMSIS_V2` `osMessageQueueNew`).
- [x] Implement `Core/Inc/flash_store.h` & `Core/Src/flash_store.c` using **Bank 2, Sector 23** (`0x081E0000`, 128 KB) with a magic key + `uint16_t` high score (`0..100`). Return `0` if invalid/erased.
- [x] Register `Core/Src/flash_store.c` in **root `CMakeLists.txt`** (NOT `touchgfx_cmake.cmake`).
- [x] Verify active Linux linker script **`STM32F429xx_FLASH.ld`** (NOT uppercase `STM32F429XX_FLASH.ld`) and confirm `FLASH` usage stays strictly below `1920K` (leave Sector 23 free). If you modify `STM32F429xx_FLASH.ld`, flag it in `## Handoff Notes` so it is not silently overwritten during manual post-regeneration syncing.
- [x] **Check:** Single firmware build passes with zero errors (and no new warnings in added files).

## Phase 2: HX711 Driver & Load-Cell Processing (Non-blocking)
- [x] Implement `Core/Inc/hx711.h` & `Core/Src/hx711.c`:
  - Enable `DWT` microsecond delay inside `HX711_Init()`.
  - Use `HX711_DOUT` (`PD6`) and `HX711_SCK` (`PD7`) macros from `Core/Inc/main.h`.
  - Provide `HX711_IsReady()` (`DOUT == GPIO_PIN_RESET`) so `defaultTask` never spins waiting.
  - Wrap each individual bit-bang `SCK` pulse in a brief critical section so preemption never exceeds `60 us`.
  - Filter open-circuit/saturation readings; tare with >= 10 valid samples.
- [x] Register `Core/Src/hx711.c` in **root `CMakeLists.txt`** (NOT `touchgfx_cmake.cmake`).
- [x] Implement impulse/peak capture (~200 ms peak window, ~1 s lockout) and linear score mapping as `#define` constants:
  - Ignore forces below `75000` (30% threshold).
  - `250000` → `100%`; clamp to `0..100`.
  - `level = percent / 10` (`0..10`).
- [x] **Check:** Single firmware build passes cleanly.
- [ ] *(Manual board test)* Confirm `PD6` is not stuck (no LCD `LTDC_B2` conflict), tare stability, and real-strike raw 24-bit peaks.

## Phase 3: `defaultTask` Game Loop & Non-blocking B1 Polling
- [x] Implement `GameTask_Step()` called inside `USER CODE` of `StartDefaultTask()` in `Core/Src/freertos.c` with `osDelay(10)` (never block the task). If placed in a new `.c` file, register it in **root `CMakeLists.txt`**.
- [x] Drain `guiToGameQueue` non-blockingly (`GUI_CMD_ARM_GO`, `GUI_CMD_DISARM`).
- [x] Implement non-blocking `B1_PollPressedEdge()` on `PA0` (active-high, **50 ms** press debounce + **50 ms** release debounce). On press, reset capture state and send `GAME_EVT_RESET_TURN`.
- [x] Read HX711 only when `isArmed && !hitAccepted && HX711_IsReady()`. On valid hit, latch `hitAccepted = 1`, `isArmed = 0`, and send `GAME_EVT_HIT`.
- [x] Expose `#define GAME_FAKE_HIT_TEST 0` helper path for testing GUI flow without hitting the load cell.
- [x] **Check:** Single firmware build passes; `StartDefaultTask()` has no blocking `while` loops waiting for B1 or HX711.

## Phase 4: TouchGFX Model & Screen 2 State Machine
- [x] In `TouchGFX/gui/src/model/Model.cpp` (`#ifndef SIMULATOR`), drain `gameToGuiQueue` with timeout `0` inside `Model::tick()` and forward events to `Screen2Presenter`.
- [x] Send `GUI_CMD_DISARM` on entering `Screen1` / leaving `Screen2`, and `GUI_CMD_ARM_GO` only when `Screen2` reaches `GO`.
- [x] Implement `Screen2View` state machine (`IDLE` → `READY` → `SET` → `GO` → `RISING` → `HOLD` → `DECAY` → `RESULT`):
  - Ignore `GAME_EVT_RESET_TURN` (B1) during `READY`, `SET`, `GO`, and bar animation (`RISING`/`HOLD`/`DECAY`). Accept B1 reset only in `IDLE` or `RESULT`.
  - Bar animation at 60 Hz: rise 1 level every 3 ticks, hold 15 ticks (~250 ms), decay 1 level every 3 ticks.
  - Anchor bottom of `barFill` inside `barContainer`: compute `newH = (level * trackH) / 10`; call `barFill.invalidate()` **before and after** `setPosition(0, trackH - newH, trackW, newH)`.
  - Guard `targetLevel == 0` when interpolating `displayPercent = hitPercent * currentLevel / targetLevel`.
  - Update `statusText` with `setTypedText(TypedText(T_STATUS_*))` + `invalidate()` — **NEVER call `resizeToCurrentText()`** (preserves centering).
  - Show `STATUS_BAD` (<40%), `STATUS_GREAT` (40–79%), `STATUS_EXCELLENT` (80%+).
  - Save new high score to Flash Sector 23 **only after** a completed result exceeds the previous high score.
- [x] **Check:** Single firmware build passes AND single Linux simulator build passes.

## Phase 5: On-Board Integration & Final Tuning (Manual)
- [ ] *(Manual)* Verify `Screen1` → `Screen2`, `B1` starts `READY → SET → GO`, and all `STATUS_*` stay centered.
- [ ] *(Manual)* Verify `B1` is ignored during countdown and animation, and second hits are ignored until next turn.
- [ ] *(Manual)* Tune HX711 scale factor and thresholds against real strikes.
- [ ] *(Manual)* Power-cycle board and confirm high score persists in Sector 23.

---

## Handoff Notes
- **Last completed phase:** Phase 5.1 polish (1..100 score remap, remove `level`, high-score reset, separate `promptText`/`statusText`, percent-driven 200 px `barFill`)
- **Files created/modified (Phase 5.1):**
  - Modified `Core/Inc/hx711.h`
  - Modified `Core/Src/hx711.c`
  - Modified `Core/Inc/game_bridge.h`
  - Modified `Core/Inc/game_task.h`
  - Modified `Core/Src/game_task.c`
  - Modified `TouchGFX/gui/include/gui/model/ModelListener.hpp`
  - Modified `TouchGFX/gui/include/gui/model/Model.hpp`
  - Modified `TouchGFX/gui/src/model/Model.cpp`
  - Modified `TouchGFX/gui/include/gui/screen2_screen/Screen2Presenter.hpp`
  - Modified `TouchGFX/gui/src/screen2_screen/Screen2Presenter.cpp`
  - Modified `TouchGFX/gui/include/gui/screen2_screen/Screen2View.hpp`
  - Modified `TouchGFX/gui/src/screen2_screen/Screen2View.cpp`
  - Updated `REPLICATION_PLAN.md`
- **`level` references removed/migrated:**
  - `Core/Inc/game_task.h`: removed `GAME_FAKE_HIT_LEVEL`
  - `Core/Inc/game_bridge.h`: replaced `uint8_t level; uint8_t reserved;` with `uint16_t reserved;` (`sizeof(GameEvent_t)` remains `8U`)
  - `Core/Inc/hx711.h`: removed `HX711_MAX_LEVEL`, removed `HX711_HitResult_t.level`, removed `uint8_t *outLevel` param from `HX711_MapDeltaToScore()`
  - `Core/Src/hx711.c`: removed `outLevel`/`level` calculation in `HX711_MapDeltaToScore()` and `HX711_CaptureStep()`
  - `Core/Src/game_task.c`: removed `level` param from `GameTask_SendEvent()` and all 3 call sites (`GAME_EVT_RESET_TURN`, fake `GAME_EVT_HIT`, real `GAME_EVT_HIT`)
  - `TouchGFX/gui/include/gui/model/ModelListener.hpp` & `TouchGFX/gui/src/model/Model.cpp`: `onGameHit(uint8_t percent, uint32_t rawPeak)`
  - `TouchGFX/gui/include/gui/screen2_screen/Screen2Presenter.hpp` & `Screen2Presenter.cpp`: `onGameHit(uint8_t percent, uint32_t rawPeak)` -> `view.onGameHit(percent)`
  - `TouchGFX/gui/include/gui/screen2_screen/Screen2View.hpp` & `Screen2View.cpp`: removed `MAX_LEVEL`, `currentLevel`, `targetLevel`, `hitPercent`, `updateBarLevel()`, `updateInterpolatedScore()`; migrated to `currentPercent`, `targetPercent`, `onGameHit(uint8_t percent)`, `updateBarPercent(uint8_t percent)`
  - Verified `FlashStore` (`FLASH_STORE_MAX_SCORE = 100U`) and `Model::saveHighScoreIfHigher()` store/compare `percent` (`0..100`), never `level`
  - Remaining grep hits for `level` in `Core/` and `TouchGFX/gui/` are only HAL/syscalls/gpio comments (`main.c`, `sysmem.c`, `syscalls.c`, `gpio.c`)
- **Animation step/timing changes:**
  - Switched from `±1 level` every `3` ticks (`0..10`, 30 ticks = 500 ms for 100% hit) to `±3%` (`BAR_PERCENT_STEP = 3U`) every `1` tick (`BAR_STEP_TICKS = 1U`) at 60 Hz (`ceil(100/3) = 34` ticks ≈ 567 ms rise, `BAR_HOLD_TICKS = 15U` ≈ 250 ms hold, 34 ticks ≈ 567 ms decay).
  - Rising updates `scoreText` directly with `currentPercent` (clamped to `targetPercent`); decay clamps to `0U` and enters `STATE_RESULT`.
- **High-score reset & UI polish notes:**
  - Added `Model::resetHighScore()` (`#ifndef SIMULATOR` calls `FlashStore_SaveHighScore(0U)` directly; RAM cache resets to `0U` only on save success, always in `SIMULATOR`), `Screen2Presenter::resetHighScore()`, and `Screen2View::onResetHighScoreClicked()` (accepted only in `STATE_IDLE` or `STATE_RESULT`).
  - Added local `scoreTextBuffer[8]` / `highScoreTextBuffer[8]` in `Screen2View` and bound via `setWildcard()` in `setupScreen()` because regenerated `Screen2ViewBase.hpp` omits designer wildcard buffers (`T_HIGHSCORE` / `T_SCORE` are `"<>%"`).
  - Separated `promptText` (`T_PROMPT_PRESS_B1`, `T_PROMPT_READY`, `T_PROMPT_SET`, `T_PROMPT_GO`) and `statusText` (`T_STATUS_BAD` `#E06C75`, `T_STATUS_GREAT` `#38BDF8`, `T_STATUS_EXCELLENT` `#F2C14E`) strictly by state without calling `resizeToCurrentText()`, invalidating on text/visibility/color changes.
  - Verified `Screen1Presenter::activate()` and `Screen2Presenter::deactivate()` still call `model->sendDisarm()`.
  - Read-only check of `Screen1ViewBase.cpp`: `playIcon` (`touchgfx::Shape<3>`, non-touchable) is added after `startButton` (draws on top).
- **Build command(s) & result:**
  - `cmake --build --preset Debug` — **PASS** (exit 0, 45/45 steps, 0 warnings/errors; `SVGDatabase.cpp` + all 4 `image_icon_theme_images_navigation_*.svg.cpp` compiled & linked). Memory: `CCMRAM: 0 B / 64 KB (0.00%)`, `RAM: 88248 B / 192 KB (44.89%)`, `FLASH: 236372 B / 2 MB (11.27%)` (strictly `< 1920K`, Sector 23 free), `SDRAM: 450 KB / 8 MB (5.49%)`.
  - `make -C TouchGFX -f simulator/gcc/Makefile user_cflags="-Wno-format-truncation"` — **PASS** (exit 0, 0 warnings/errors; `SVGDatabase.cpp` + all 4 `image_icon_theme_images_navigation_*.svg.cpp` compiled & linked into `TouchGFX/build/bin/simulator.out`).
- **Pending compiler errors:** None
- **Key `#define` / constants (Phase 1–5.1):**
  - `game_bridge.h`: `GAME_TO_GUI_QUEUE_LEN` (`8U`), `GUI_TO_GAME_QUEUE_LEN` (`4U`), `GameEventType_t` (`GAME_EVT_HIT`, `GAME_EVT_RESET_TURN`, `GAME_EVT_HIGH_SCORE`), `GuiCommand_t` (`GUI_CMD_DISARM`, `GUI_CMD_ARM_GO`), `GameEvent_t` (8 bytes: `type`, `percent`, `uint16_t reserved`, `rawPeak`), `extern osMessageQueueId_t gameToGuiQueueHandle`, `extern osMessageQueueId_t guiToGameQueueHandle` (guarded by `#ifndef SIMULATOR`)
  - `flash_store.h` / `.c`: `FLASH_STORE_SECTOR_ADDR` (`0x081E0000UL`), `FLASH_STORE_SECTOR_SIZE` (`128UL * 1024UL`), `FLASH_STORE_MAGIC` (`0x48535431UL`), `FLASH_STORE_MAX_SCORE` (`100U`), `FlashStore_LoadHighScore(void)`, `FlashStore_SaveHighScore(uint16_t highScore)`
  - `hx711.h` / `.c`: `HX711_GAIN_128_PULSES` (`1U`), `HX711_GAIN_32_PULSES` (`2U`), `HX711_GAIN_64_PULSES` (`3U`), `HX711_DEFAULT_GAIN_PULSES`, `HX711_SCK_PULSE_US` (`1U`), `HX711_RAW_SAT_POS` (`8388607L`), `HX711_RAW_SAT_NEG` (`-8388608L`), `HX711_TARE_SAMPLES` (`10U`), `HX711_PEAK_WINDOW_MS` (`200U`), `HX711_LOCKOUT_MS` (`1000U`), `HX711_SCORE_THRESHOLD_RAW` (`15000UL`), `HX711_SCORE_FULL_SCALE_RAW` (`250000UL`, tunable for 20kg cell), `HX711_MAX_PERCENT` (`100U`), `HX711_HitResult_t` (`rawPeak`, `percent`), `HX711_MapDeltaToScore(rawDelta, outPercent)` (maps valid deltas to `1..100%`)
  - `game_task.h` / `.c`: `GAME_TASK_PERIOD_MS` (`10U`), `B1_DEBOUNCE_PRESS_MS` (`50U`), `B1_DEBOUNCE_RELEASE_MS` (`50U`), `GAME_FAKE_HIT_TEST` (`0`), `GAME_FAKE_HIT_DELAY_MS` (`300U`), `GAME_FAKE_HIT_PERCENT` (`85U`), `GAME_FAKE_HIT_RAW_PEAK` (`212500UL`), `GameTask_Init()`, `GameTask_Step()`, `B1_PollPressedEdge(uint32_t nowMs)`
  - TouchGFX GUI (`ModelListener.hpp`, `Model.hpp`/`.cpp`, `Screen1Presenter.cpp`, `Screen2Presenter.hpp`/`.cpp`, `Screen2View.hpp`/`.cpp`): `Model::resetHighScore()`, `Screen2Presenter::resetHighScore()`, `Screen2View::onResetHighScoreClicked()`, `COUNTDOWN_STAGE_TICKS` (`60U`), `BAR_STEP_TICKS` (`1U`), `BAR_PERCENT_STEP` (`3U`), `BAR_HOLD_TICKS` (`15U`), `MAX_PERCENT` (`100U`), `SCORE_GREAT_THRESHOLD` (`40U`), `SCORE_EXCELLENT_THRESHOLD` (`80U`), `SCORE_BUFFER_SIZE` (`8U`), `HIGH_SCORE_BUFFER_SIZE` (`8U`), `barFill` = `2 px` per `1%` on `200 px` `barContainer` (`36 px` wide; `0%` → `0 px`, `1..100%` → `2..200 px`, `barContainer.invalidate()` on every update)
- **Firmware build command:** `cmake --build --preset Debug`
- **Firmware artifact:** `build/Debug/Template.elf`
- **Simulator build command:** `make -C TouchGFX -f simulator/gcc/Makefile user_cflags="-Wno-format-truncation"`
- **Simulator run binary:** `TouchGFX/build/bin/simulator.out` (manual visual check)
- **Flash command (manual only):** `openocd -f board/stm32f429discovery.cfg -c "program build/Debug/Template.elf verify reset exit"`
- **CMake / Linker watch-outs:** Add new `Core/Src/*.c` files ONLY in root `CMakeLists.txt` (never `touchgfx_cmake.cmake`, which may be overwritten after regeneration). Active linker script is `STM32F429xx_FLASH.ld`. `STM32F429xx_FLASH.ld` customized: `No`.
- **Linux simulator env note:** `build/linux/*.out` tools already have `+x`; `ruby-nokogiri`, `libsdl2-dev`, and `libsdl2-image-dev` are installed. Pass `user_cflags="-Wno-format-truncation"` (do not edit `Middlewares/` or `Makefile`).
- **Key pins:** `HX711_DOUT` = `PD6`, `HX711_SCK` = `PD7`, `B1_BTN` = `PA0`
- **Next phase:** Phase 5 (On-Board Integration & Final Tuning (Manual))