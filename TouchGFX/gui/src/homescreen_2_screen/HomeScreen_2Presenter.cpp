#include <gui/homescreen_2_screen/HomeScreen_2View.hpp>
#include <gui/homescreen_2_screen/HomeScreen_2Presenter.hpp>

HomeScreen_2Presenter::HomeScreen_2Presenter(HomeScreen_2View& v)
    : view(v)
{

}

void HomeScreen_2Presenter::activate()
{

}

void HomeScreen_2Presenter::deactivate()
{

}

void HomeScreen_2Presenter::tick()
{
    view.handleTimeDisplayTick();
}
