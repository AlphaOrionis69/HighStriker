#ifndef MODELLISTENER_HPP
#define MODELLISTENER_HPP

#include <stdint.h>
#include <gui/model/Model.hpp>

class ModelListener
{
public:
    ModelListener() : model(0) {}
    
    virtual ~ModelListener() {}

    void bind(Model* m)
    {
        model = m;
    }

    virtual void onGameHit(uint8_t percent, uint8_t level, uint32_t rawPeak) {}
    virtual void onGameResetTurn() {}
    virtual void onGameHighScore(uint16_t highScore) {}
protected:
    Model* model;
};

#endif // MODELLISTENER_HPP
