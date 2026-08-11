#ifndef SCREEN3PRESENTER_HPP
#define SCREEN3PRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <mvp/Presenter.hpp>

using namespace touchgfx;

class Screen3View;
class Model;

class Screen3Presenter : public touchgfx::Presenter, public ModelListener
{
public:
    Screen3Presenter(Screen3View& v);

    virtual void activate();
    virtual void deactivate();
    virtual void tick();

    virtual ~Screen3Presenter() {}

    Model* getModel() { return model; }

private:
    Screen3Presenter();

    Screen3View& view;
    bool lastPosture;
    bool lastFatigue;
};

#endif // SCREEN3PRESENTER_HPP
