#include <gui/homescreen_1_screen/HomeScreen_1View.hpp>
#include <gui/homescreen_1_screen/HomeScreen_1Presenter.hpp>
#include <gui/model/Model.hpp>

HomeScreen_1Presenter::HomeScreen_1Presenter(HomeScreen_1View& v)
    : view(v)
{
}

void HomeScreen_1Presenter::activate()
{
    /* 语音指令"开启定时功能"自动开始倒计时 */
    extern volatile uint8_t g_voice_auto_start_timer;
    if (g_voice_auto_start_timer)
    {
        g_voice_auto_start_timer = 0;
        view.startTimerAuto();
        return;
    }

    /* 恢复暂停状态 (从其他界面返回时) */
    if (model->isTimerPaused())
    {
        model->setFocusMinute(model->getTimerPausedMin());
        view.restorePausedState(
            model->getTimerPausedMin(),
            model->getTimerPausedSec(),
            model->getTimerSavedMin());
    }
    else
    {
        /* 首次进入或无暂停状态 */
        int16_t minute = model->getFocusMinute();
        view.updateMinuteText(minute);
    }
}

void HomeScreen_1Presenter::deactivate()
{
}

void HomeScreen_1Presenter::tick()
{
    view.handleFocusTimerTick();
    view.handleTimeDisplayTick();
}

void HomeScreen_1Presenter::decreaseMinute()
{
    int16_t currentMin = model->getFocusMinute();
    if (currentMin > FOCUS_MIN_MIN) {
        currentMin--;
    }
    model->setFocusMinute(currentMin);
    view.updateMinuteText(currentMin);
}

void HomeScreen_1Presenter::increaseMinute()
{
    int16_t currentMin = model->getFocusMinute();
    if (currentMin < FOCUS_MIN_MAX) {
        currentMin++;
    }
    model->setFocusMinute(currentMin);
    view.updateMinuteText(currentMin);
}
