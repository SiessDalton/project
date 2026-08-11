#ifndef SCREEN1PRESENTER_HPP
#define SCREEN1PRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <gui/model/Model.hpp>
#include <mvp/Presenter.hpp>

using namespace touchgfx;

class Screen1View;

class Screen1Presenter : public touchgfx::Presenter, public ModelListener
{
public:
    Screen1Presenter(Screen1View& v);

    /**
     * The activate function is called automatically when this screen is "switched in"
     * (ie. made active). Initialization logic can be placed here.
     */
    virtual void activate();
    virtual void deactivate();
    virtual void tick();

    virtual ~Screen1Presenter() {}

    Model* getModel() { return model; }

private:
    Screen1Presenter();

    Screen1View& view;
    bool lastAutoBright;
};

#endif // SCREEN1PRESENTER_HPP
