#include <gui/homescreen_1_screen/HomeScreen_1View.hpp>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/Color.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <images/BitmapDatabase.hpp>
#include <string.h>

static bool g_dataOK = false;

#ifndef SIMULATOR
extern "C" {
#include "./BSP/Motor/motor.h"
}
#endif

#ifndef SIMULATOR
extern "C" {
#include "usart.h"
}
#endif

HomeScreen_1View::HomeScreen_1View()
    : focusPlusBtnClickedCallback(this, &HomeScreen_1View::onFocusPlusBtnClicked),
      focusMinusBtnClickedCallback(this, &HomeScreen_1View::onFocusMinusBtnClicked),
      focusStartBtnClickedCallback(this, &HomeScreen_1View::onFocusStartBtnClicked),
      focusResetBtnClickedCallback(this, &HomeScreen_1View::onFocusResetBtnClicked),
      focusReturnBtnClickedCallback(this, &HomeScreen_1View::onFocusReturnBtnClicked),
      focusSeconds(0),
      focusRunning(false),
      tickCounter(0),
      savedFocusMinute(0),
      dispTick(0),
      lastHour(-1), lastMinute(-1),
      lastMonth(-1), lastDay(-1), lastWeekday(-1),
      lastTemp(-999),
      lastBatteryPct(-1)
{
    memset(lastWeatherDesc, 0, sizeof(lastWeatherDesc));
}

void HomeScreen_1View::setupScreen()
{
    HomeScreen_1ViewBase::setupScreen();

    if (!g_dataOK) {
        timeText.setVisible(false);
        dateText.setVisible(false);
        weatherIcon.setVisible(false);
        weatherText.setVisible(false);
        batteryText.setVisible(false);
    }

    // ---- 网络时间实时显示 (3组件) ----

    dynHourText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMEHOUR));
    dynHourText.setPosition(10, 7, 20, 15);
    dynHourText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynHourText.setTouchable(false);
    add(dynHourText);

    dynColonText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMECOLON));
    dynColonText.setPosition(30, 7, 8, 15);
    dynColonText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynColonText.setTouchable(false);
    add(dynColonText);

    dynMinText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMEMIN));
    dynMinText.setPosition(38, 7, 20, 15);
    dynMinText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynMinText.setTouchable(false);
    add(dynMinText);

    // 数据到达前隐藏时间
    dynHourText.setVisible(false);
    dynColonText.setVisible(false);
    dynMinText.setVisible(false);

    // 日期显示 (替代静态 dateText) — 拆分组件, 数据到达前隐藏
    dynMonthNum.setVisible(false);
    dynYueLabel.setVisible(false);
    dynDayNum.setVisible(false);
    dynRiLabel.setVisible(false);
    dynZhouLabel.setVisible(false);
    dynWeekdayCN.setVisible(false);
    dynMonthNum.setTypedText(touchgfx::TypedText(T___SINGLEUSE_DATENUM));
    dynMonthNum.setPosition(69, 6, 15, 17);
    dynMonthNum.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynMonthNum.setTouchable(false);
    add(dynMonthNum);
    dynYueLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_LBLYUE));
    dynYueLabel.setPosition(82, 6, 15, 17);
    dynYueLabel.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynYueLabel.setTouchable(false);
    add(dynYueLabel);
    dynDayNum.setTypedText(touchgfx::TypedText(T___SINGLEUSE_DATENUM));
    dynDayNum.setPosition(95, 6, 15, 17);
    dynDayNum.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynDayNum.setTouchable(false);
    add(dynDayNum);
    dynRiLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_LBLRI));
    dynRiLabel.setPosition(108, 6, 15, 17);
    dynRiLabel.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynRiLabel.setTouchable(false);
    add(dynRiLabel);
    dynZhouLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_LBLZHOU));
    dynZhouLabel.setPosition(123, 6, 15, 17);
    dynZhouLabel.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynZhouLabel.setTouchable(false);
    add(dynZhouLabel);
    dynWeekdayCN.setTypedText(touchgfx::TypedText(T___SINGLEUSE_WEEKDAYCN));
    dynWeekdayCN.setPosition(136, 6, 20, 17);
    dynWeekdayCN.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynWeekdayCN.setTouchable(false);
    add(dynWeekdayCN);

    // 天气显示 (替代静态 weatherText) — 拆分组件, 数据到达前隐藏
    weatherIcon.setVisible(false);
    weatherText.setVisible(false);
    dynWeatherDesc.setVisible(false);
    dynTempNum.setVisible(false);
    dynDegLabel.setVisible(false);
    dynWeatherDesc.setTypedText(touchgfx::TypedText(T___SINGLEUSE_WEATHERWILD));
    dynWeatherDesc.setPosition(327, 7, 40, 17);
    dynWeatherDesc.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynWeatherDesc.setTouchable(false);
    add(dynWeatherDesc);
    dynTempNum.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TEMPNUM));
    dynTempNum.setPosition(367, 7, 20, 17);
    dynTempNum.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynTempNum.setTouchable(false);
    add(dynTempNum);
    dynDegLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_LBLC));
    dynDegLabel.setPosition(387, 7, 20, 17);
    dynDegLabel.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynDegLabel.setTouchable(false);
    add(dynDegLabel);

    // 电池电量显示 (替代静态 batteryText + batteryIcon 由 Base 管理)
    batteryText.setVisible(false);
    dynBatteryText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TEMPNUM));
    dynBatteryText.setPosition(443, 7, 35, 17);
    dynBatteryText.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynBatteryText.setTouchable(false);
    add(dynBatteryText);

    updateBatteryDisplay();

    // Set button callbacks
    focusPlusBtn.setAction(focusPlusBtnClickedCallback);
    focusMinusBtn.setAction(focusMinusBtnClickedCallback);
    focusStartBtn.setAction(focusStartBtnClickedCallback);
    focusResetBtn.setAction(focusResetBtnClickedCallback);
    focusReturnBtn.setAction(focusReturnBtnClickedCallback);

    // Hide base class static TextAreas
    focusColonText.setVisible(false);

    // Create dynamic TextAreaWithOneWildcard for big number display
    dynMinuteText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_WILDMIN));
    dynMinuteText.setPosition(208, 85, 50, 30);
    dynMinuteText.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynMinuteText.setTouchable(false);
    add(dynMinuteText);

    dynSecondText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_WILDSEC));
    dynSecondText.setPosition(243, 85, 50, 30);
    dynSecondText.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynSecondText.setTouchable(false);
    add(dynSecondText);

    // Create dynamic label for set minute value
    dynMinLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_WILDMINSET));
    dynMinLabel.setPosition(219, 173, 30, 25);
    dynMinLabel.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynMinLabel.setTouchable(false);
    add(dynMinLabel);

    // Initialize timer state
    focusRunning = false;
    tickCounter  = 0;
    focusSeconds = 0;
    savedFocusMinute = 0;

    // Display initial minute value (activate() will override if paused)
    int16_t minute = presenter->getModel()->getFocusMinute();
    updateMinuteText(minute);
}

void HomeScreen_1View::tearDownScreen()
{
    /* 离开界面时自动暂停并保存走时 */
    if (focusRunning)
    {
        presenter->getModel()->saveTimerState(
            presenter->getModel()->getFocusMinute(),
            focusSeconds,
            savedFocusMinute);
    }
    HomeScreen_1ViewBase::tearDownScreen();
}

void HomeScreen_1View::handleTimeDisplayTick()
{
    dispTick++;
    if (dispTick < 60) return;
    dispTick = 0;

    int h = presenter->getModel()->getNetworkHour();
    int m = presenter->getModel()->getNetworkMinute();

    if (!g_dataOK && (h != 8 || m != 12)) g_dataOK = true;

    if (g_dataOK && (h != lastHour || m != lastMinute))
    {
        lastHour = h;
        lastMinute = m;
        hourBuf[0] = (touchgfx::Unicode::UnicodeChar)('0' + h / 10);
        hourBuf[1] = (touchgfx::Unicode::UnicodeChar)('0' + h % 10);
        hourBuf[2] = 0;
        dynHourText.setWildcard1(hourBuf);
        dynHourText.setVisible(true);
        dynHourText.invalidate();
        dynColonText.setVisible(true);
        dynColonText.invalidate();
        minBuf[0] = (touchgfx::Unicode::UnicodeChar)('0' + m / 10);
        minBuf[1] = (touchgfx::Unicode::UnicodeChar)('0' + m % 10);
        minBuf[2] = 0;
        dynMinText.setWildcard1(minBuf);
        dynMinText.setVisible(true);
        dynMinText.invalidate();
    }

    updateDateWeather();
    updateBatteryDisplay();
}

void HomeScreen_1View::updateDateWeather()
{
    static const uint16_t WD_CH[] = {0x4E00,0x4E8C,0x4E09,0x56DB,0x4E94,0x516D,0x65E5};

    int mo = presenter->getModel()->getSimMonth();
    int dy = presenter->getModel()->getSimDay();
    int wd = presenter->getModel()->getSimWeekday();

    if (g_dataOK && (mo != lastMonth || dy != lastDay || wd != lastWeekday))
    {
        lastMonth = mo;
        lastDay = dy;
        lastWeekday = wd;

        int n = 0;
        if (mo >= 10) monthNumBuf[n++] = '0' + mo / 10;
        monthNumBuf[n++] = '0' + mo % 10;
        monthNumBuf[n] = 0;
        dynMonthNum.setWildcard1(monthNumBuf);
        dynMonthNum.setVisible(true);
        dynMonthNum.invalidate();
        dynYueLabel.setVisible(true);
        dynYueLabel.invalidate();
        dynYueLabel.setX(mo >= 10 ? 82 : 76);

        n = 0;
        if (dy >= 10) dayNumBuf[n++] = '0' + dy / 10;
        dayNumBuf[n++] = '0' + dy % 10;
        dayNumBuf[n] = 0;
        dynDayNum.setWildcard1(dayNumBuf);
        dynDayNum.setVisible(true);
        dynDayNum.invalidate();
        dynRiLabel.setX(dy >= 10 ? 108 : 102);
        dynRiLabel.setVisible(true);
        dynRiLabel.invalidate();
        dynZhouLabel.setVisible(true);
        dynZhouLabel.invalidate();

        weekdayCNBuf[0] = (wd >= 1 && wd <= 7) ? WD_CH[wd - 1] : 0x4E00;
        weekdayCNBuf[1] = 0;
        dynWeekdayCN.setWildcard1(weekdayCNBuf);
        dynWeekdayCN.setVisible(true);
        dynWeekdayCN.invalidate();
    }

    int temp = presenter->getModel()->getSimTemp();
    uint16_t newDesc[8];
    presenter->getModel()->getWeatherDesc(newDesc, 8);

    bool descChanged = false;
    for (int i = 0; i < 8; i++) {
        if (newDesc[i] != lastWeatherDesc[i]) { descChanged = true; break; }
    }

    if (g_dataOK && (temp != lastTemp || descChanged))
    {
        lastTemp = temp;
        memcpy(lastWeatherDesc, newDesc, sizeof(lastWeatherDesc));

        memcpy(weatherBuf, newDesc, sizeof(weatherBuf));
        dynWeatherDesc.setWildcard1(weatherBuf);
        dynWeatherDesc.setVisible(true);
        dynWeatherDesc.invalidate();
        dynTempNum.setVisible(true);
        dynTempNum.invalidate();
        dynDegLabel.setVisible(true);
        dynDegLabel.invalidate();

        tempNumBuf[0] = (temp >= 10) ? ('0' + temp / 10) : 0;
        tempNumBuf[1] = '0' + temp % 10;
        tempNumBuf[2] = 0;
        dynTempNum.setWildcard1(tempNumBuf);
        dynTempNum.invalidate();
    }
}

void HomeScreen_1View::updateMinuteText(int minute)
{
    // Update big number display (two digits)
    int tens = minute / 10;
    int ones = minute % 10;
    minuteTextBuf[0] = (Unicode::UnicodeChar)('0' + tens);
    minuteTextBuf[1] = (Unicode::UnicodeChar)('0' + ones);
    minuteTextBuf[2] = 0;
    dynMinuteText.setWildcard1(minuteTextBuf);
    dynMinuteText.invalidate();

    // Update second display (always 00 when adjusting)
    secondTextBuf[0] = '0';
    secondTextBuf[1] = '0';
    secondTextBuf[2] = 0;
    dynSecondText.setWildcard1(secondTextBuf);
    dynSecondText.invalidate();

    // Update set-minute label (only shows set value, not countdown)
    minLabelBuf[0] = (Unicode::UnicodeChar)('0' + tens);
    minLabelBuf[1] = (Unicode::UnicodeChar)('0' + ones);
    minLabelBuf[2] = 0;
    dynMinLabel.setWildcard1(minLabelBuf);
    dynMinLabel.invalidate();
}

void HomeScreen_1View::updateDisplay()
{
    int16_t minute = presenter->getModel()->getFocusMinute();
    int totalSeconds = minute * 60 + focusSeconds;
    int min = totalSeconds / 60;
    int sec = totalSeconds % 60;

    // Update big number minute text
    minuteTextBuf[0] = (Unicode::UnicodeChar)('0' + min / 10);
    minuteTextBuf[1] = (Unicode::UnicodeChar)('0' + min % 10);
    minuteTextBuf[2] = 0;
    dynMinuteText.setWildcard1(minuteTextBuf);
    dynMinuteText.invalidate();

    // Update big number second text
    secondTextBuf[0] = (Unicode::UnicodeChar)('0' + sec / 10);
    secondTextBuf[1] = (Unicode::UnicodeChar)('0' + sec % 10);
    secondTextBuf[2] = 0;
    dynSecondText.setWildcard1(secondTextBuf);
    dynSecondText.invalidate();

    // Note: dynMinLabel is NOT updated here - it only shows the SET time
}

void HomeScreen_1View::startTimer()
{
    int16_t minute = presenter->getModel()->getFocusMinute();
    if (minute == 0 && focusSeconds == 0) return;
    if (savedFocusMinute == 0) savedFocusMinute = minute;  // Only save on first start
    focusRunning = true;
    tickCounter  = 0;
    presenter->getModel()->clearTimerState();
}

void HomeScreen_1View::resetTimer()
{
    if (!focusRunning && savedFocusMinute == 0) return;  // Not started yet, do nothing
    presenter->getModel()->setFocusMinute(savedFocusMinute);
    updateMinuteText(savedFocusMinute);
    focusRunning = false;
    tickCounter  = 0;
    focusSeconds = 0;
    focusStartBtn.forceState(false);
    focusStartBtn.invalidate();
    presenter->getModel()->clearTimerState();
}

void HomeScreen_1View::decrementTime()
{
    int16_t minute = presenter->getModel()->getFocusMinute();
    int totalSeconds = minute * 60 + focusSeconds;

    if (totalSeconds > 0)
    {
        totalSeconds--;
        minute = totalSeconds / 60;
        focusSeconds = totalSeconds % 60;
        presenter->getModel()->setFocusMinute(minute);
        updateDisplay();
    }
    else
    {
        focusRunning = false;
        focusStartBtn.forceState(false);
        focusStartBtn.invalidate();
        presenter->getModel()->clearTimerState();
#ifndef SIMULATOR
        Motor_Vibrate();   /* 定时结束 → 马达振动提醒 */
#endif
    }
}

void HomeScreen_1View::handleFocusTimerTick()
{
    if (!focusRunning) return;

    tickCounter++;
    if (tickCounter >= FOCUS_FPS)
    {
        tickCounter = 0;
        decrementTime();
    }
}

void HomeScreen_1View::onFocusPlusBtnClicked(const touchgfx::AbstractButton& btn)
{
    if (focusRunning) return;
    int16_t minute = presenter->getModel()->getFocusMinute();
    if (minute < 60) {
        minute++;
    }
    presenter->getModel()->setFocusMinute(minute);
    focusSeconds = 0;
    presenter->getModel()->clearTimerState();
    updateMinuteText(minute);
}

void HomeScreen_1View::onFocusMinusBtnClicked(const touchgfx::AbstractButton& btn)
{
    if (focusRunning) return;
    int16_t minute = presenter->getModel()->getFocusMinute();
    if (minute > 0) {
        minute--;
    }
    presenter->getModel()->setFocusMinute(minute);
    focusSeconds = 0;
    presenter->getModel()->clearTimerState();
    updateMinuteText(minute);
}

void HomeScreen_1View::onFocusStartBtnClicked(const touchgfx::AbstractButton& btn)
{
    if (focusRunning)
    {
        // Pause: stop countdown, keep current time
        focusRunning = false;
        presenter->getModel()->saveTimerState(
            presenter->getModel()->getFocusMinute(),
            focusSeconds,
            savedFocusMinute);
    }
    else
    {
        // Resume or start
        startTimer();
    }
}

void HomeScreen_1View::onFocusResetBtnClicked(const touchgfx::AbstractButton& btn)
{
    resetTimer();
}

void HomeScreen_1View::onFocusReturnBtnClicked(const touchgfx::AbstractButton& btn)
{
    /* tearDownScreen() 会自动保存走时, 此处直接切换 */
    application().gotoHomeScreenScreenNoTransition();
}

void HomeScreen_1View::startTimerAuto()
{
    int16_t minute = presenter->getModel()->getFocusMinute();
    if (minute > 0)
    {
        savedFocusMinute = minute;
        focusRunning = true;
        tickCounter = 0;
        focusStartBtn.forceState(true);
        focusStartBtn.invalidate();
        presenter->getModel()->clearTimerState();
    }
}

void HomeScreen_1View::restorePausedState(uint16_t min, uint16_t sec, uint16_t savedMin)
{
    presenter->getModel()->setFocusMinute(min);
    focusSeconds = sec;
    savedFocusMinute = savedMin;
    focusRunning = false;
    focusStartBtn.forceState(false);
    focusStartBtn.invalidate();
    updateDisplay();
}

void HomeScreen_1View::updateBatteryDisplay()
{
    int pct = presenter->getModel()->getBatteryPercentage();

    /* 变化时才刷新 */
    if (pct == lastBatteryPct) return;
    lastBatteryPct = pct;

    /* 更新电量百分比文本 "85%" */
    int n = 0;
    if (pct >= 100) {
        batteryBuf[n++] = '1';
        batteryBuf[n++] = '0';
        batteryBuf[n++] = '0';
    } else if (pct >= 10) {
        batteryBuf[n++] = '0' + pct / 10;
        batteryBuf[n++] = '0' + pct % 10;
    } else {
        batteryBuf[n++] = '0' + pct;
    }
    batteryBuf[n++] = '%';
    batteryBuf[n] = 0;
    dynBatteryText.setWildcard1(batteryBuf);
    dynBatteryText.invalidate();

    /* 更新电池图标 */
    uint16_t iconId;
    if (pct >= 75)
        iconId = BITMAP_BATTERY_FULL_ID;
    else if (pct >= 50)
        iconId = BITMAP_BATTERY_BODY_ID;
    else if (pct >= 25)
        iconId = BITMAP_BATTERY_HALF_ID;
    else
        iconId = BITMAP_BATTERY_LOW_ID;

    batteryIcon.setBitmap(touchgfx::Bitmap(iconId));
    batteryIcon.invalidate();
}
