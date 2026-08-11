#ifndef HOMESCREENVIEW_HPP
#define HOMESCREENVIEW_HPP

#include <gui_generated/homescreen_screen/HomeScreenViewBase.hpp>
#include <gui/homescreen_screen/HomeScreenPresenter.hpp>
#include <touchgfx/widgets/TextAreaWithWildcard.hpp>

class HomeScreenView : public HomeScreenViewBase
{
public:
    HomeScreenView();
    virtual ~HomeScreenView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    void handleTimeDisplayTick();
protected:
    void onFocusBtnClicked(const touchgfx::AbstractButton& btn);
    void onSleepBtnClicked(const touchgfx::AbstractButton& btn);
    void onMoreBtnClicked(const touchgfx::AbstractButton& btn);

    touchgfx::Callback<HomeScreenView, const touchgfx::AbstractButton&> focusBtnClickedCallback;
    touchgfx::Callback<HomeScreenView, const touchgfx::AbstractButton&> sleepBtnClickedCallback;
    touchgfx::Callback<HomeScreenView, const touchgfx::AbstractButton&> moreBtnClickedCallback;

    // 网络时间显示 (3组件: 小时 + 冒号 + 分钟)
    static const uint16_t TIME_BUF_SIZE = 4;
    touchgfx::TextAreaWithOneWildcard dynHourText;
    touchgfx::TextArea          dynColonText;
    touchgfx::TextAreaWithOneWildcard dynMinText;
    touchgfx::Unicode::UnicodeChar hourBuf[TIME_BUF_SIZE];
    touchgfx::Unicode::UnicodeChar minBuf[TIME_BUF_SIZE];

    // 日期显示 (拆分: 数字月 + 月 + 数字日 + 日 + 周 + 星期)
    static const uint16_t DIGIT_BUF = 4;
    touchgfx::TextAreaWithOneWildcard dynMonthNum;
    touchgfx::TextArea          dynYueLabel;
    touchgfx::TextAreaWithOneWildcard dynDayNum;
    touchgfx::TextArea          dynRiLabel;
    touchgfx::TextArea          dynZhouLabel;
    touchgfx::TextAreaWithOneWildcard dynWeekdayCN;
    touchgfx::Unicode::UnicodeChar monthNumBuf[DIGIT_BUF];
    touchgfx::Unicode::UnicodeChar dayNumBuf[DIGIT_BUF];
    touchgfx::Unicode::UnicodeChar weekdayCNBuf[4];

    // 天气显示 (拆分: 天气描述 + 数字温度 + °C)
    touchgfx::TextAreaWithOneWildcard dynWeatherDesc;
    touchgfx::TextAreaWithOneWildcard dynTempNum;
    touchgfx::TextArea          dynDegLabel;
    touchgfx::Unicode::UnicodeChar weatherBuf[8];
    touchgfx::Unicode::UnicodeChar tempNumBuf[DIGIT_BUF];

    void updateDateWeather();

    // 电池电量显示 (替代静态 batteryText)
    static const uint16_t BAT_BUF_SIZE = 5;
    touchgfx::TextAreaWithOneWildcard dynBatteryText;
    touchgfx::Unicode::UnicodeChar batteryBuf[BAT_BUF_SIZE];

    void updateBatteryDisplay();

    // 性能优化：缓存上次显示的值，只在变化时 invalidate
    uint16_t dispTick;
    int lastHour, lastMinute;
    int lastMonth, lastDay, lastWeekday;
    int lastTemp;
    int lastBatteryPct;
    uint16_t lastWeatherDesc[8];
};

#endif // HOMESCREENVIEW_HPP
