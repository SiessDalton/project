#include <gui/screen1_screen/Screen1View.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>
#include <gui/model/Model.hpp>

Screen1Presenter::Screen1Presenter(Screen1View& v)
    : view(v), lastAutoBright(false)
{

}

void Screen1Presenter::activate()
{
    /* 同步自动亮度 toggle 状态 */
    lastAutoBright = model->isAutoBrightEnabled();
    view.setAutoBrightState(lastAutoBright);
}

void Screen1Presenter::deactivate()
{

}

void Screen1Presenter::tick()
{
    /* 检测语音控制的自动亮度变化 */
    bool cur = model->isAutoBrightEnabled();
    if (cur != lastAutoBright)
    {
        lastAutoBright = cur;
        view.setAutoBrightState(cur);
    }
}
