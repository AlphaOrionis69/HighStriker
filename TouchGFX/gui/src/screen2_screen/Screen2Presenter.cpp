#include <gui/screen2_screen/Screen2View.hpp>
#include <gui/screen2_screen/Screen2Presenter.hpp>

Screen2Presenter::Screen2Presenter(Screen2View& v)
    : view(v)
{

}

void Screen2Presenter::activate()
{
    model->sendDisarm();
    view.setHighScore(model->getHighScore());
}

void Screen2Presenter::deactivate()
{
    model->sendDisarm();
}

void Screen2Presenter::onGameHit(uint8_t percent, uint32_t rawPeak)
{
    (void)rawPeak;
    view.onGameHit(percent);
}

void Screen2Presenter::onGameResetTurn()
{
    view.onGameResetTurn();
}

void Screen2Presenter::onGameHighScore(uint16_t highScore)
{
    view.setHighScore(highScore);
}

void Screen2Presenter::armGo()
{
    model->sendArmGo();
}

void Screen2Presenter::disarm()
{
    model->sendDisarm();
}

uint16_t Screen2Presenter::getHighScore()
{
    return model->getHighScore();
}

bool Screen2Presenter::commitHighScore(uint16_t score)
{
    return model->saveHighScoreIfHigher(score);
}

bool Screen2Presenter::resetHighScore()
{
    return model->resetHighScore();
}
