#ifndef FRONTENDAPPLICATION_HPP
#define FRONTENDAPPLICATION_HPP

#include <gui_generated/common/FrontendApplicationBase.hpp>

class FrontendHeap;

using namespace touchgfx;

class FrontendApplication : public FrontendApplicationBase
{
public:
    FrontendApplication(Model& m, FrontendHeap& heap);
    virtual ~FrontendApplication() { }

    virtual void changeToStartScreen()
    {
        gotoHomeScreenScreenNoTransition();
    }

    virtual void handleTickEvent()
    {
        model.tick();
        FrontendApplicationBase::handleTickEvent();
    }

    // Navigation: HomeScreen -> HomeScreen_1 (专注模式)
    void gotoHomeScreen_1ScreenNoTransition();

    // Navigation: HomeScreen -> HomeScreen_2 (助眠模式)
    void gotoHomeScreen_2ScreenNoTransition();

    // Navigation: HomeScreen_1/HomeScreen_2 -> HomeScreen (返回主页)
    void gotoHomeScreenScreenNoTransition();

    // HomeScreen -> Screen1
    void gotoScreen1ScreenNoTransition();

    // Screen1 -> Screen2
    void gotoScreen2ScreenNoTransition();

    // Screen1 -> Screen3 (健康检测)
    void gotoScreen3ScreenNoTransition();

    // 自动亮度语音控制 (直接生效, 不跳转页面)
    void setAutoBright(bool on);

    // 健康检测语音控制 (直接生效, 不跳转页面)
    // isPosture=true→坐姿, isPosture=false→疲劳; on=true→开, on=false→关
    void setHealthToggle(bool isPosture, bool on);

    Model& getModel() { return model; }

private:
    touchgfx::Callback<FrontendApplication> transitionCallbackUser;

    void gotoHomeScreen_1ScreenNoTransitionImpl();
    void gotoHomeScreen_2ScreenNoTransitionImpl();
    void gotoHomeScreenScreenNoTransitionImpl();
    void gotoScreen2ScreenNoTransitionImpl();
    void gotoScreen1ScreenNoTransitionImpl();
    void gotoScreen3ScreenNoTransitionImpl();
};

#endif // FRONTENDAPPLICATION_HPP
