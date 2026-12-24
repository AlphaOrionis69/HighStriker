#include <gui/model/Model.hpp>
#include <gui/model/ModelListener.hpp>

#ifndef SIMULATOR
#include "game_bridge.h"
#include "flash_store.h"
#endif

Model::Model()
    : modelListener(0),
      highScore(0U),
      highScoreLoaded(false)
{
}

void Model::ensureHighScoreLoaded()
{
    if (!highScoreLoaded)
    {
#ifndef SIMULATOR
        uint16_t stored = FlashStore_LoadHighScore();
        if (stored > MAX_HIGH_SCORE)
        {
            stored = MAX_HIGH_SCORE;
        }
        highScore = stored;
#else
        highScore = 0U;
#endif
        highScoreLoaded = true;
    }
}

void Model::tick()
{
#ifndef SIMULATOR
    if (gameToGuiQueueHandle == NULL)
    {
        return;
    }

    GameEvent_t evt;
    for (uint32_t i = 0U; i < GAME_TO_GUI_QUEUE_LEN; ++i)
    {
        if (osMessageQueueGet(gameToGuiQueueHandle, &evt, NULL, 0U) != osOK)
        {
            break;
        }

        if (evt.type == static_cast<uint8_t>(GAME_EVT_HIT))
        {
            if (modelListener != 0)
            {
                modelListener->onGameHit(evt.percent, evt.rawPeak);
            }
        }
        else if (evt.type == static_cast<uint8_t>(GAME_EVT_RESET_TURN))
        {
            if (modelListener != 0)
            {
                modelListener->onGameResetTurn();
            }
        }
        else if (evt.type == static_cast<uint8_t>(GAME_EVT_HIGH_SCORE))
        {
            uint16_t score = static_cast<uint16_t>(evt.percent);
            if (score > MAX_HIGH_SCORE)
            {
                score = MAX_HIGH_SCORE;
            }
            highScore = score;
            highScoreLoaded = true;
            if (modelListener != 0)
            {
                modelListener->onGameHighScore(highScore);
            }
        }
    }
#endif
}

void Model::sendDisarm()
{
#ifndef SIMULATOR
    if (guiToGameQueueHandle != NULL)
    {
        const uint8_t cmd = static_cast<uint8_t>(GUI_CMD_DISARM);
        (void)osMessageQueuePut(guiToGameQueueHandle, &cmd, 0U, 0U);
    }
#endif
}

void Model::sendArmGo()
{
#ifndef SIMULATOR
    if (guiToGameQueueHandle != NULL)
    {
        const uint8_t cmd = static_cast<uint8_t>(GUI_CMD_ARM_GO);
        (void)osMessageQueuePut(guiToGameQueueHandle, &cmd, 0U, 0U);
    }
#endif
}

uint16_t Model::getHighScore()
{
    ensureHighScoreLoaded();
    return highScore;
}

bool Model::saveHighScoreIfHigher(uint16_t score)
{
    ensureHighScoreLoaded();

    if (score > MAX_HIGH_SCORE)
    {
        score = MAX_HIGH_SCORE;
    }

    if (score <= highScore)
    {
        return false;
    }

#ifndef SIMULATOR
    if (!FlashStore_SaveHighScore(score))
    {
        return false;
    }
#endif

    highScore = score;
    return true;
}

bool Model::resetHighScore()
{
#ifndef SIMULATOR
    if (!FlashStore_SaveHighScore(0U))
    {
        return false;
    }
#endif

    highScore = 0U;
    highScoreLoaded = true;
    return true;
}
