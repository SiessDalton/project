#ifndef HOMESCREEN_2VIEW_HPP
#define HOMESCREEN_2VIEW_HPP

#include <gui_generated/homescreen_2_screen/HomeScreen_2ViewBase.hpp>
#include <gui/homescreen_2_screen/HomeScreen_2Presenter.hpp>
#include <touchgfx/widgets/TextAreaWithWildcard.hpp>

class HomeScreen_2View : public HomeScreen_2ViewBase
{
public:
    HomeScreen_2View();
    virtual ~HomeScreen_2View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    void handleTimeDisplayTick();
protected:
    void onSleepPlayBtnClicked(const touchgfx::AbstractButton& btn);
    void onSleepStopBtnClicked(const touchgfx::AbstractButton& btn);
    void onToggleBtnClicked(const touchgfx::AbstractButton& btn);
    void onReturnBtnClicked(const touchgfx::AbstractButton& btn);

    touchgfx::Callback<HomeScreen_2View, const touchgfx::AbstractButton&> sleepPlayBtnClickedCallback;
    touchgfx::Callback<HomeScreen_2View, const touchgfx::AbstractButton&> sleepStopBtnClickedCallback;
    touchgfx::Callback<HomeScreen_2View, const touchgfx::AbstractButton&> toggleBtnClickedCallback;
    touchgfx::Callback<HomeScreen_2View, const touchgfx::AbstractButton&> returnBtnClickedCallback;

    // 网络时间显示 (3组件)
    static const uint16_t TIME_BUF_SIZE = 4;
    touchgfx::TextAreaWithOneWildcard dynHourText;
    touchgfx::TextArea          dynColonText;
    touchgfx::TextAreaWithOneWildcard dynMinText;
    touchgfx::Unicode::UnicodeChar hourBuf[TIME_BUF_SIZE];
    touchgfx::Unicode::UnicodeChar minBuf[TIME_BUF_SIZE];
};

#endif // HOMESCREEN_2VIEW_HPP
