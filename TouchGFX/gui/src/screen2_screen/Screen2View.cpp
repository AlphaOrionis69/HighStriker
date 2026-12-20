#include <gui/screen2_screen/Screen2View.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <touchgfx/TypedText.hpp>
#include <touchgfx/Unicode.hpp>

Screen2View::Screen2View()
    : state(STATE_IDLE),
      stateTicks(0U),
      animTicks(0U),
      currentLevel(0U),
      targetLevel(0U),
      hitPercent(0U)
{
}

void Screen2View::setupScreen()
{
    Screen2ViewBase::setupScreen();

    state = STATE_IDLE;
    stateTicks = 0U;
    animTicks = 0U;
    currentLevel = 0U;
    targetLevel = 0U;
    hitPercent = 0U;

    updateBarLevel(0U);
    updateScoreText(0U);
    updateHighScoreText(presenter->getHighScore());
    setStatusText(T_STATUS_IDLE);
}

void Screen2View::tearDownScreen()
{
    Screen2ViewBase::tearDownScreen();
}

void Screen2View::handleTickEvent()
{
    Screen2ViewBase::handleTickEvent();

    switch (state)
    {
    case STATE_IDLE:
    case STATE_GO:
    case STATE_RESULT:
        break;

    case STATE_READY:
        stateTicks++;
        if (stateTicks >= COUNTDOWN_STAGE_TICKS)
        {
            state = STATE_SET;
            stateTicks = 0U;
            setStatusText(T_STATUS_SET);
        }
        break;

    case STATE_SET:
        stateTicks++;
        if (stateTicks >= COUNTDOWN_STAGE_TICKS)
        {
            state = STATE_GO;
            stateTicks = 0U;
            setStatusText(T_STATUS_GO);
            presenter->armGo();
        }
        break;

    case STATE_RISING:
        animTicks++;
        if (animTicks >= BAR_STEP_TICKS)
        {
            animTicks = 0U;
            if (currentLevel < targetLevel)
            {
                currentLevel++;
                updateBarLevel(currentLevel);
                updateInterpolatedScore();
            }
            if (currentLevel >= targetLevel)
            {
                state = STATE_HOLD;
                animTicks = 0U;
            }
        }
        break;

    case STATE_HOLD:
        animTicks++;
        if (animTicks >= BAR_HOLD_TICKS)
        {
            state = STATE_DECAY;
            animTicks = 0U;
        }
        break;

    case STATE_DECAY:
        animTicks++;
        if (animTicks >= BAR_STEP_TICKS)
        {
            animTicks = 0U;
            if (currentLevel > 0U)
            {
                currentLevel--;
                updateBarLevel(currentLevel);
            }
            if (currentLevel == 0U)
            {
                enterResultState();
            }
        }
        break;

    default:
        state = STATE_IDLE;
        stateTicks = 0U;
        animTicks = 0U;
        break;
    }
}

void Screen2View::onGameResetTurn()
{
    if ((state != STATE_IDLE) && (state != STATE_RESULT))
    {
        return;
    }

    hitPercent = 0U;
    targetLevel = 0U;
    currentLevel = 0U;
    stateTicks = 0U;
    animTicks = 0U;

    presenter->disarm();
    updateBarLevel(0U);
    updateScoreText(0U);

    state = STATE_READY;
    setStatusText(T_STATUS_READY);
}

void Screen2View::onGameHit(uint8_t percent, uint8_t level)
{
    if (state != STATE_GO)
    {
        return;
    }

    if (percent > MAX_PERCENT)
    {
        percent = MAX_PERCENT;
    }
    if (level > MAX_LEVEL)
    {
        level = MAX_LEVEL;
    }

    hitPercent = percent;
    targetLevel = level;
    currentLevel = 0U;
    animTicks = 0U;

    if (targetLevel == 0U)
    {
        updateBarLevel(0U);
        updateScoreText(hitPercent);
        state = STATE_HOLD;
    }
    else
    {
        state = STATE_RISING;
    }
}

void Screen2View::setHighScore(uint16_t score)
{
    if (score > MAX_PERCENT)
    {
        score = MAX_PERCENT;
    }
    updateHighScoreText(score);
}

void Screen2View::setStatusText(uint16_t typedTextId)
{
    /* Never call resizeToCurrentText() so designer centering is preserved. */
    statusText.setTypedText(touchgfx::TypedText(typedTextId));
    statusText.invalidate();
}

void Screen2View::updateBarLevel(uint8_t level)
{
    if (level > MAX_LEVEL)
    {
        level = MAX_LEVEL;
    }

    const int16_t trackW = barTrack.getWidth();
    const int16_t trackH = barTrack.getHeight();
    const int16_t newH = static_cast<int16_t>((static_cast<int32_t>(level) * trackH) / MAX_LEVEL);

    barFill.invalidate();
    barFill.setPosition(0, static_cast<int16_t>(trackH - newH), trackW, newH);
    barFill.invalidate();
}

void Screen2View::updateScoreText(uint16_t percent)
{
    if (percent > MAX_PERCENT)
    {
        percent = MAX_PERCENT;
    }

    Unicode::snprintf(scoreTextBuffer, SCORETEXT_SIZE, "%u", static_cast<unsigned int>(percent));
    scoreText.invalidate();
}

void Screen2View::updateHighScoreText(uint16_t score)
{
    if (score > MAX_PERCENT)
    {
        score = MAX_PERCENT;
    }

    Unicode::snprintf(highScoreTextBuffer, HIGHSCORETEXT_SIZE, "%u", static_cast<unsigned int>(score));
    highScoreText.invalidate();
}

void Screen2View::updateInterpolatedScore()
{
    uint16_t displayPercent = 0U;

    if (targetLevel > 0U)
    {
        displayPercent = static_cast<uint16_t>(
            (static_cast<uint16_t>(hitPercent) * currentLevel) / targetLevel);
    }

    updateScoreText(displayPercent);
}

void Screen2View::enterResultState()
{
    state = STATE_RESULT;
    stateTicks = 0U;
    animTicks = 0U;

    updateScoreText(hitPercent);

    if (hitPercent < SCORE_GREAT_THRESHOLD)
    {
        setStatusText(T_STATUS_BAD);
    }
    else if (hitPercent < SCORE_EXCELLENT_THRESHOLD)
    {
        setStatusText(T_STATUS_GREAT);
    }
    else
    {
        setStatusText(T_STATUS_EXCELLENT);
    }

    if (presenter->commitHighScore(hitPercent))
    {
        updateHighScoreText(hitPercent);
    }
}
