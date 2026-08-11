#include <gui/screen3_screen/Screen3View.hpp>
#include <gui/screen3_screen/Screen3Presenter.hpp>
#include <gui/model/Model.hpp>

Screen3Presenter::Screen3Presenter(Screen3View& v)
    : view(v), lastPosture(false), lastFatigue(false)
{

}

void Screen3Presenter::activate()
{
    /* 同步 toggle 状态 */
    lastPosture = model->isPostureEnabled();
    lastFatigue = model->isFatigueEnabled();
    view.setPostureState(lastPosture);
    view.setFatigueState(lastFatigue);
}

void Screen3Presenter::deactivate()
{

}

void Screen3Presenter::tick()
{
    view.handleDisplayTick();

    /* 检测语音控制的 toggle 变化 */
    bool curP = model->isPostureEnabled();
    if (curP != lastPosture)
    {
        lastPosture = curP;
        view.setPostureState(curP);
    }
    bool curF = model->isFatigueEnabled();
    if (curF != lastFatigue)
    {
        lastFatigue = curF;
        view.setFatigueState(curF);
    }
}
