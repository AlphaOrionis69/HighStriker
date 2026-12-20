#ifndef SCREEN2VIEW_HPP
#define SCREEN2VIEW_HPP

#include <stdint.h>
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

    void onGameHit(uint8_t percent, uint8_t level);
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
    static const uint16_t BAR_STEP_TICKS = 3U;
    static const uint16_t BAR_HOLD_TICKS = 15U;
    static const uint8_t MAX_LEVEL = 10U;
    static const uint8_t MAX_PERCENT = 100U;
    static const uint8_t SCORE_GREAT_THRESHOLD = 40U;
    static const uint8_t SCORE_EXCELLENT_THRESHOLD = 80U;

    void setStatusText(uint16_t typedTextId);
    void updateBarLevel(uint8_t level);
    void updateScoreText(uint16_t percent);
    void updateHighScoreText(uint16_t score);
    void updateInterpolatedScore();
    void enterResultState();

    GameState state;
    uint16_t stateTicks;
    uint16_t animTicks;
    uint8_t currentLevel;
    uint8_t targetLevel;
    uint8_t hitPercent;
};

#endif // SCREEN2VIEW_HPP
