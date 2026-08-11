#ifndef SCREEN3VIEW_HPP
#define SCREEN3VIEW_HPP

#include <gui_generated/screen3_screen/Screen3ViewBase.hpp>
#include <gui/screen3_screen/Screen3Presenter.hpp>
#include <touchgfx/widgets/TextAreaWithWildcard.hpp>

class Screen3View : public Screen3ViewBase
{
public:
    Screen3View();
    virtual ~Screen3View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    void handleDisplayTick();

    void setPostureState(bool on);  /* 语音控制坐姿toggle */
    void setFatigueState(bool on);  /* 语音控制疲劳toggle */
protected:
    void onBtnBackHomeClicked(const touchgfx::AbstractButton& btn);
    void onBtnBackMoreClicked(const touchgfx::AbstractButton& btn);
    void onPostureToggled(const touchgfx::AbstractButton& btn);
    void onFatigueToggled(const touchgfx::AbstractButton& btn);

    touchgfx::Callback<Screen3View, const touchgfx::AbstractButton&> btnBackHomeClickedCallback;
    touchgfx::Callback<Screen3View, const touchgfx::AbstractButton&> btnBackMoreClickedCallback;
    touchgfx::Callback<Screen3View, const touchgfx::AbstractButton&> postureToggleClickedCallback;
    touchgfx::Callback<Screen3View, const touchgfx::AbstractButton&> fatigueToggleClickedCallback;

    // 动态通配符
    touchgfx::TextAreaWithOneWildcard dynPostureText;
    touchgfx::TextAreaWithOneWildcard dynFatigueText;
    touchgfx::Unicode::UnicodeChar postureBuf[16];
    touchgfx::Unicode::UnicodeChar fatigueBuf[16];

    uint16_t displayTick;
    uint32_t lastToggleTick;
};

#endif // SCREEN3VIEW_HPP
