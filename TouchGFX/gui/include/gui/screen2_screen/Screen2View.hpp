#ifndef SCREEN2VIEW_HPP
#define SCREEN2VIEW_HPP

#include <stdint.h>
#include <touchgfx/hal/Types.hpp>
#include <touchgfx/Unicode.hpp>
#include <gui_generated/screen2_screen/Screen2ViewBase.hpp>
#include <gui/screen2_screen/Screen2Presenter.hpp>

class Screen2View : public Screen2ViewBase
{
public:
    Screen2View();
    virtual ~Screen2View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    virtual void handleTickEvent();

    virtual void onResetHighScoreClicked();

    void onGameHit(uint8_t percent);
    void onGameResetTurn();
    void setHighScore(uint16_t score);

protected:
    enum GameState
    {
        STATE_IDLE = 0,
        STATE_READY,
        STATE_SET,
        STATE_GO,
        STATE_RISING,
        STATE_HOLD,
        STATE_DECAY,
        STATE_RESULT
    };

    static const uint16_t COUNTDOWN_STAGE_TICKS = 60U;
    static const uint16_t BAR_STEP_TICKS = 1U;
    static const uint8_t BAR_RISE_DIV = 8U;
    static const uint8_t BAR_RISE_MAX_STEP = 6U;
    static const uint8_t BAR_DECAY_STEP = 3U;
    static const uint16_t BAR_HOLD_TICKS = 15U;
    static const uint8_t FLASH_DEFER_TICKS = 2U;
    static const uint8_t MAX_PERCENT = 100U;
    static const uint8_t SCORE_GREAT_THRESHOLD = 40U;
    static const uint8_t SCORE_EXCELLENT_THRESHOLD = 80U;
    static const uint16_t SCORE_BUFFER_SIZE = 8U;
    static const uint16_t HIGH_SCORE_BUFFER_SIZE = 8U;

    void setPromptText(uint16_t typedTextId);
    void hidePromptText();
    void setStatusResult(uint16_t typedTextId, touchgfx::colortype color);
    void hideStatusText();
    void updateBarPercent(uint8_t percent);
    void updateScoreText(uint16_t percent);
    void updateHighScoreText(uint16_t score);
    void enterHoldState();
    void servicePendingFlash();
    void flushPendingFlash();
    void enterResultState();

    touchgfx::Unicode::UnicodeChar scoreTextBuffer[SCORE_BUFFER_SIZE];
    touchgfx::Unicode::UnicodeChar highScoreTextBuffer[HIGH_SCORE_BUFFER_SIZE];

    GameState state;
    uint16_t stateTicks;
    uint16_t animTicks;
    uint8_t currentPercent;
    uint8_t targetPercent;
    bool pendingHighScoreSave;
    bool pendingHighScoreReset;
    uint16_t pendingSaveScore;
    uint8_t flashDeferTicks;
};

#endif // SCREEN2VIEW_HPP
