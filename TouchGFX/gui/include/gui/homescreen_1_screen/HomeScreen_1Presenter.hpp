#ifndef HOMESCREEN_1PRESENTER_HPP
#define HOMESCREEN_1PRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <mvp/Presenter.hpp>

using namespace touchgfx;

class HomeScreen_1View;
class Model;

class HomeScreen_1Presenter : public touchgfx::Presenter, public ModelListener
{
public:
    HomeScreen_1Presenter(HomeScreen_1View& v);

    virtual void activate();
    virtual void deactivate();
    virtual void tick();

    virtual ~HomeScreen_1Presenter() {}

    Model* getModel() { return model; }

    void decreaseMinute();
    void increaseMinute();

private:
    HomeScreen_1Presenter();

    HomeScreen_1View& view;

    static const int16_t FOCUS_MIN_MIN = 0;
    static const int16_t FOCUS_MIN_MAX = 60;
};

#endif // HOMESCREEN_1PRESENTER_HPP
