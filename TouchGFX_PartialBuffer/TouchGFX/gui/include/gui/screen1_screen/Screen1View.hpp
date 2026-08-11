#ifndef SCREEN1VIEW_HPP
#define SCREEN1VIEW_HPP

#include <gui_generated/screen1_screen/Screen1ViewBase.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>

class Screen1View : public Screen1ViewBase
{
public:
    Screen1View();
    virtual ~Screen1View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    void setAutoBrightState(bool on);  /* 语音控制自动亮度 */

protected:
    void onTempDetailBtnClicked(const touchgfx::AbstractButton& btn);
    void onBtnBackHomeClicked(const touchgfx::AbstractButton& btn);
    void onBtnFocusModeClicked(const touchgfx::AbstractButton& btn);
    void onBtnSleepModeClicked(const touchgfx::AbstractButton& btn);
    void onHealthBtnClicked(const touchgfx::AbstractButton& btn);
    void onAutoBrightToggled(const touchgfx::AbstractButton& btn);

    touchgfx::Callback<Screen1View, const touchgfx::AbstractButton&> tempDetailBtnClickedCallback;
    touchgfx::Callback<Screen1View, const touchgfx::AbstractButton&> btnBackHomeClickedCallback;
    touchgfx::Callback<Screen1View, const touchgfx::AbstractButton&> btnFocusModeClickedCallback;
    touchgfx::Callback<Screen1View, const touchgfx::AbstractButton&> btnSleepModeClickedCallback;
    touchgfx::Callback<Screen1View, const touchgfx::AbstractButton&> autoBrightToggledCallback;
    touchgfx::Callback<Screen1View, const touchgfx::AbstractButton&> healthBtnClickedCallback;
};

#endif // SCREEN1VIEW_HPP
