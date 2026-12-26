#include <gui/screen2_screen/Screen2View.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/TypedText.hpp>
#include <touchgfx/Unicode.hpp>

Screen2View::Screen2View()
    : state(STATE_IDLE),
      stateTicks(0U),
      animTicks(0U),
      currentPercent(0U),
      targetPercent(0U),
      pendingHighScoreSave(false),
      pendingHighScoreReset(false),
      pendingSaveScore(0U),
      flashDeferTicks(0U)
{
    scoreTextBuffer[0] = 0;
    highScoreTextBuffer[0] = 0;
}

void Screen2View::setupScreen()
{
    Screen2ViewBase::setupScreen();

    scoreText.setWildcard(scoreTextBuffer);
    highScoreText.setWildcard(highScoreTextBuffer);

    state = STATE_IDLE;
    stateTicks = 0U;
    animTicks = 0U;
    currentPercent = 0U;
    targetPercent = 0U;
    pendingHighScoreSave = false;
    pendingHighScoreReset = false;
    pendingSaveScore = 0U;
    flashDeferTicks = 0U;

    updateBarPercent(0U);
    updateScoreText(0U);
    updateHighScoreText(presenter->getHighScore());
    setPromptText(T_PROMPT_PRESS_B1);
    hideStatusText();
}

void Screen2View::tearDownScreen()
{
    flushPendingFlash();
    Screen2ViewBase::tearDownScreen();
}

void Screen2View::handleTickEvent()
{
    Screen2ViewBase::handleTickEvent();

    switch (state)
    {
    case STATE_IDLE:
    case STATE_RESULT:
        servicePendingFlash();
        break;

    case STATE_GO:
        break;

    case STATE_READY:
        stateTicks++;
        if (stateTicks >= COUNTDOWN_STAGE_TICKS)
        {
            state = STATE_SET;
            stateTicks = 0U;
            setPromptText(T_PROMPT_SET);
            hideStatusText();
        }
        break;

    case STATE_SET:
        stateTicks++;
        if (stateTicks >= COUNTDOWN_STAGE_TICKS)
        {
            state = STATE_GO;
            stateTicks = 0U;
            setPromptText(T_PROMPT_GO);
            hideStatusText();
            presenter->armGo();
        }
        break;

    case STATE_RISING:
        animTicks++;
        if (animTicks >= BAR_STEP_TICKS)
        {
            animTicks = 0U;
            if (currentPercent < targetPercent)
            {
                const uint8_t remaining = static_cast<uint8_t>(targetPercent - currentPercent);
                uint8_t step = static_cast<uint8_t>(remaining / BAR_RISE_DIV);
                if (step < 1U)
                {
                    step = 1U;
                }
                else if (step > BAR_RISE_MAX_STEP)
                {
                    step = BAR_RISE_MAX_STEP;
                }
                if (step > remaining)
                {
                    step = remaining;
                }
                currentPercent = static_cast<uint8_t>(currentPercent + step);
                updateBarPercent(currentPercent);
                updateScoreText(currentPercent);
            }
            if (currentPercent >= targetPercent)
            {
                enterHoldState();
            }
        }
        break;

    case STATE_HOLD:
        servicePendingFlash();
        animTicks++;
        if (animTicks >= BAR_HOLD_TICKS)
        {
            flushPendingFlash();
            state = STATE_DECAY;
            animTicks = 0U;
        }
        break;

    case STATE_DECAY:
        animTicks++;
        if (animTicks >= BAR_STEP_TICKS)
        {
            animTicks = 0U;
            if (currentPercent > 0U)
            {
                currentPercent = (currentPercent > BAR_DECAY_STEP)
                                     ? static_cast<uint8_t>(currentPercent - BAR_DECAY_STEP)
                                     : 0U;
                updateBarPercent(currentPercent);
            }
            if (currentPercent == 0U)
            {
                enterResultState();
            }
        }
        break;

    default:
        state = STATE_IDLE;
        stateTicks = 0U;
        animTicks = 0U;
        setPromptText(T_PROMPT_PRESS_B1);
        hideStatusText();
        break;
    }
}

void Screen2View::onResetHighScoreClicked()
{
    if ((state != STATE_IDLE) && (state != STATE_RESULT))
    {
        return;
    }

    pendingHighScoreSave = false;
    pendingSaveScore = 0U;

    updateHighScoreText(0U);
    pendingHighScoreReset = true;
    flashDeferTicks = FLASH_DEFER_TICKS;
}

void Screen2View::onGameResetTurn()
{
    if ((state != STATE_IDLE) && (state != STATE_RESULT))
    {
        return;
    }

    flushPendingFlash();

    targetPercent = 0U;
    currentPercent = 0U;
    stateTicks = 0U;
    animTicks = 0U;

    presenter->disarm();
    updateBarPercent(0U);
    updateScoreText(0U);

    state = STATE_READY;
    hideStatusText();
    setPromptText(T_PROMPT_READY);
}

void Screen2View::onGameHit(uint8_t percent)
{
    if (state != STATE_GO)
    {
        return;
    }

    if (percent > MAX_PERCENT)
    {
        percent = MAX_PERCENT;
    }

    targetPercent = percent;
    currentPercent = 0U;
    animTicks = 0U;

    hidePromptText();
    hideStatusText();

    if (targetPercent == 0U)
    {
        updateBarPercent(0U);
        enterHoldState();
    }
    else
    {
        state = STATE_RISING;
    }
}

void Screen2View::setHighScore(uint16_t score)
{
    if (pendingHighScoreSave || pendingHighScoreReset)
    {
        return;
    }
    if (score > MAX_PERCENT)
    {
        score = MAX_PERCENT;
    }
    updateHighScoreText(score);
}

void Screen2View::setPromptText(uint16_t typedTextId)
{
    /* Never call resizeToCurrentText() so designer centering is preserved. */
    promptText.setTypedText(touchgfx::TypedText(typedTextId));
    promptText.setVisible(true);
    promptText.invalidate();
}

void Screen2View::hidePromptText()
{
    promptText.invalidate();
    promptText.setVisible(false);
}

void Screen2View::setStatusResult(uint16_t typedTextId, touchgfx::colortype color)
{
    /* Never call resizeToCurrentText() so designer centering is preserved. */
    statusText.setTypedText(touchgfx::TypedText(typedTextId));
    statusText.setColor(color);
    statusText.setVisible(true);
    statusText.invalidate();
}

void Screen2View::hideStatusText()
{
    statusText.invalidate();
    statusText.setVisible(false);
}

void Screen2View::updateBarPercent(uint8_t percent)
{
    if (percent > MAX_PERCENT)
    {
        percent = MAX_PERCENT;
    }

    const int16_t barW = barContainer.getWidth();
    const int16_t barH = barContainer.getHeight();
    int16_t fillH = static_cast<int16_t>(
        (static_cast<uint32_t>(percent) * static_cast<uint32_t>(barH)) / MAX_PERCENT);
    if (fillH < 0)
    {
        fillH = 0;
    }
    else if (fillH > barH)
    {
        fillH = barH;
    }

    barFill.setPosition(0, static_cast<int16_t>(barH - fillH), barW, fillH);
    barContainer.invalidate();
}

void Screen2View::updateScoreText(uint16_t percent)
{
    if (percent > MAX_PERCENT)
    {
        percent = MAX_PERCENT;
    }

    Unicode::snprintf(scoreTextBuffer, SCORE_BUFFER_SIZE, "%u", static_cast<unsigned int>(percent));
    scoreText.invalidate();
}

void Screen2View::updateHighScoreText(uint16_t score)
{
    if (score > MAX_PERCENT)
    {
        score = MAX_PERCENT;
    }

    Unicode::snprintf(highScoreTextBuffer, HIGH_SCORE_BUFFER_SIZE, "%u", static_cast<unsigned int>(score));
    highScoreText.invalidate();
}

void Screen2View::enterHoldState()
{
    state = STATE_HOLD;
    animTicks = 0U;

    updateScoreText(targetPercent);

    if (targetPercent < SCORE_GREAT_THRESHOLD)
    {
        setStatusResult(T_STATUS_BAD, touchgfx::Color::getColorFromRGB(0xE0, 0x6C, 0x75));
    }
    else if (targetPercent < SCORE_EXCELLENT_THRESHOLD)
    {
        setStatusResult(T_STATUS_GREAT, touchgfx::Color::getColorFromRGB(0x38, 0xBD, 0xF8));
    }
    else
    {
        setStatusResult(T_STATUS_EXCELLENT, touchgfx::Color::getColorFromRGB(0xF2, 0xC1, 0x4E));
    }

    if (targetPercent > presenter->getHighScore())
    {
        updateHighScoreText(targetPercent);
        pendingHighScoreSave = true;
        pendingHighScoreReset = false;
        pendingSaveScore = targetPercent;
        flashDeferTicks = FLASH_DEFER_TICKS;
    }
}

void Screen2View::servicePendingFlash()
{
    if (!pendingHighScoreReset && !pendingHighScoreSave)
    {
        return;
    }

    if (flashDeferTicks > 0U)
    {
        flashDeferTicks--;
    }

    if (flashDeferTicks == 0U)
    {
        flushPendingFlash();
    }
}

void Screen2View::flushPendingFlash()
{
    if (!pendingHighScoreReset && !pendingHighScoreSave)
    {
        return;
    }

    const bool doReset = pendingHighScoreReset;
    const uint16_t scoreToSave = pendingSaveScore;

    pendingHighScoreReset = false;
    pendingHighScoreSave = false;
    pendingSaveScore = 0U;
    flashDeferTicks = 0U;

    bool ok = false;
    if (doReset)
    {
        ok = presenter->resetHighScore();
    }
    else
    {
        ok = presenter->commitHighScore(scoreToSave);
    }

    if (!ok)
    {
        updateHighScoreText(presenter->getHighScore());
    }
}

void Screen2View::enterResultState()
{
    state = STATE_RESULT;
    stateTicks = 0U;
    animTicks = 0U;

    updateScoreText(targetPercent);
    setPromptText(T_PROMPT_PRESS_B1);
}
