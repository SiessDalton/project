#ifndef HOMESCREEN_1VIEW_HPP
#define HOMESCREEN_1VIEW_HPP

#include <gui_generated/homescreen_1_screen/HomeScreen_1ViewBase.hpp>
#include <gui/homescreen_1_screen/HomeScreen_1Presenter.hpp>
#include <touchgfx/widgets/TextAreaWithWildcard.hpp>

class HomeScreen_1View : public HomeScreen_1ViewBase
{
public:
    HomeScreen_1View();
    virtual ~HomeScreen_1View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    void updateMinuteText(int minute);
    void handleFocusTimerTick();
    void handleTimeDisplayTick();
    void startTimerAuto();  /* 语音指令自动开始倒计时 */
    void restorePausedState(uint16_t min, uint16_t sec, uint16_t savedMin);  /* 恢复暂停走时 */

protected:
    void onFocusPlusBtnClicked(const touchgfx::AbstractButton& btn);
    void onFocusMinusBtnClicked(const touchgfx::AbstractButton& btn);
    void onFocusStartBtnClicked(const touchgfx::AbstractButton& btn);
    void onFocusResetBtnClicked(const touchgfx::AbstractButton& btn);
    void onFocusReturnBtnClicked(const touchgfx::AbstractButton& btn);

    touchgfx::Callback<HomeScreen_1View, const touchgfx::AbstractButton&> focusPlusBtnClickedCallback;
    touchgfx::Callback<HomeScreen_1View, const touchgfx::AbstractButton&> focusMinusBtnClickedCallback;
    touchgfx::Callback<HomeScreen_1View, const touchgfx::AbstractButton&> focusStartBtnClickedCallback;
    touchgfx::Callback<HomeScreen_1View, const touchgfx::AbstractButton&> focusResetBtnClickedCallback;
    touchgfx::Callback<HomeScreen_1View, const touchgfx::AbstractButton&> focusReturnBtnClickedCallback;

    static const uint16_t FOCUS_MIN_DEFAULT = 25;
    static const uint16_t FOCUS_FPS = 60;
    static const uint16_t WC_BUF_SIZE = 12;

    uint16_t focusSeconds;
    bool     focusRunning;
    uint16_t tickCounter;
    int16_t  savedFocusMinute;

    // Dynamic wildcard text areas
    touchgfx::TextAreaWithOneWildcard dynMinuteText;
    touchgfx::TextAreaWithOneWildcard dynSecondText;
    touchgfx::TextAreaWithOneWildcard dynMinLabel;

    // Buffers for wildcards
    touchgfx::Unicode::UnicodeChar minuteTextBuf[WC_BUF_SIZE];
    touchgfx::Unicode::UnicodeChar secondTextBuf[WC_BUF_SIZE];
    touchgfx::Unicode::UnicodeChar minLabelBuf[WC_BUF_SIZE];

    // Timer methods
    void startTimer();
    void resetTimer();
    void decrementTime();
    void updateDisplay();

    // 网络时间显示 (3组件)
    static const uint16_t TIME_BUF_SIZE = 4;
    touchgfx::TextAreaWithOneWildcard dynHourText;
    touchgfx::TextArea          dynColonText;
    touchgfx::TextAreaWithOneWildcard dynMinText;
    touchgfx::Unicode::UnicodeChar hourBuf[TIME_BUF_SIZE];
    touchgfx::Unicode::UnicodeChar minBuf[TIME_BUF_SIZE];

    // 日期显示 (拆分组件)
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

    // 天气显示 (拆分组件)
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

    // 性能优化：缓存
    uint16_t dispTick;
    int lastHour, lastMinute;
    int lastMonth, lastDay, lastWeekday;
    int lastTemp;
    int lastBatteryPct;
    uint16_t lastWeatherDesc[8];
};

#endif // HOMESCREEN_1VIEW_HPP
