#ifndef MODEL_HPP
#define MODEL_HPP

#include <stdint.h>

class ModelListener;

class Model
{
public:
    Model();

    void bind(ModelListener* listener)
    {
        modelListener = listener;
    }

    void tick();
    void sendDisarm();
    void sendArmGo();
    uint16_t getHighScore();
    bool saveHighScoreIfHigher(uint16_t score);
    bool resetHighScore();

protected:
    ModelListener* modelListener;

private:
    static const uint16_t MAX_HIGH_SCORE = 100U;

    void ensureHighScoreLoaded();

    uint16_t highScore;
    bool highScoreLoaded;
};

#endif // MODEL_HPP
