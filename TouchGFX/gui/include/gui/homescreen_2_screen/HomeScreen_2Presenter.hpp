#ifndef HOMESCREEN_2PRESENTER_HPP
#define HOMESCREEN_2PRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <mvp/Presenter.hpp>

using namespace touchgfx;

class HomeScreen_2View;
class Model;

class HomeScreen_2Presenter : public touchgfx::Presenter, public ModelListener
{
public:
    HomeScreen_2Presenter(HomeScreen_2View& v);

    /**
     * The activate function is called automatically when this screen is "switched in"
     * (ie. made active). Initialization logic can be placed here.
     */
    virtual void activate();

    /**
     * The deactivate function is called automatically when this screen is "switched out"
     * (ie. made inactive). Teardown functionality can be placed here.
     */
    virtual void deactivate();

    virtual void tick();

    virtual ~HomeScreen_2Presenter() {}

    Model* getModel() { return model; }

private:
    HomeScreen_2Presenter();

    HomeScreen_2View& view;
};

#endif // HOMESCREEN_2PRESENTER_HPP
