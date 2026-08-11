#include <gui/homescreen_screen/HomeScreenView.hpp>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/Color.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <images/BitmapDatabase.hpp>
#include <string.h>

static bool g_dataOK = false;  /* OneNET 数据到达后永久true */

#ifndef SIMULATOR
extern "C" {
#include "usart.h"
}
static void dbg_cb(const char *s)
{
    uint16_t len = 0;
    while (s[len]) len++;
    HAL_UART_Transmit(&huart1, (uint8_t*)s, len, 200);
}
#else
#include <cstdio>
static void dbg_cb(const char *s) { printf("%s", s); }
#endif

HomeScreenView::HomeScreenView()
    : focusBtnClickedCallback(this, &HomeScreenView::onFocusBtnClicked),
      sleepBtnClickedCallback(this, &HomeScreenView::onSleepBtnClicked),
      moreBtnClickedCallback(this, &HomeScreenView::onMoreBtnClicked),
      dispTick(0),
      lastHour(-1), lastMinute(-1),
      lastMonth(7), lastDay(2), lastWeekday(3),  /* 和 Model 默认值一致, 避免首次触发显示 */
      lastTemp(-999),
      lastBatteryPct(-1)
{
    memset(lastWeatherDesc, 0, sizeof(lastWeatherDesc));
}

void HomeScreenView::setupScreen()
{
    HomeScreenViewBase::setupScreen();

    /* 首次加载时隐藏静态默认组件, 数据到达后不再隐藏 */
    if (!g_dataOK) {
        timeText.setVisible(false);
        dateText.setVisible(false);
        weatherIcon.setVisible(false);
        weatherText.setVisible(false);
        batteryText.setVisible(false);
    }

    // ---- 网络时间动态显示 (3组件) ----
    if (!g_dataOK) timeText.setVisible(false);

    // 小时
    dynHourText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMEHOUR));
    dynHourText.setPosition(10, 7, 20, 15);
    dynHourText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynHourText.setTouchable(false);
    if (!g_dataOK) dynHourText.setVisible(false);
    add(dynHourText);

    // 冒号
    dynColonText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMECOLON));
    dynColonText.setPosition(30, 7, 8, 15);
    dynColonText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynColonText.setTouchable(false);
    if (!g_dataOK) dynColonText.setVisible(false);
    add(dynColonText);

    // 分钟
    dynMinText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMEMIN));
    dynMinText.setPosition(38, 7, 20, 15);
    dynMinText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynMinText.setTouchable(false);
    if (!g_dataOK) dynMinText.setVisible(false);
    add(dynMinText);

    // 初始不填充默认值, 等 OneNET 数据到达后显示

    // 日期动态显示 (拆分组件)
    if (!g_dataOK) dateText.setVisible(false);
    dynMonthNum.setTypedText(touchgfx::TypedText(T___SINGLEUSE_DATENUM));
    dynMonthNum.setPosition(69, 6, 15, 17);
    dynMonthNum.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynMonthNum.setTouchable(false);
    if (!g_dataOK) dynMonthNum.setVisible(false);
    add(dynMonthNum);
    dynYueLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_LBLYUE));
    dynYueLabel.setPosition(82, 6, 15, 17);
    dynYueLabel.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynYueLabel.setTouchable(false);
    if (!g_dataOK) dynYueLabel.setVisible(false);
    add(dynYueLabel);
    dynDayNum.setTypedText(touchgfx::TypedText(T___SINGLEUSE_DATENUM));
    dynDayNum.setPosition(95, 6, 15, 17);
    dynDayNum.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynDayNum.setTouchable(false);
    if (!g_dataOK) dynDayNum.setVisible(false);
    add(dynDayNum);
    dynRiLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_LBLRI));
    dynRiLabel.setPosition(108, 6, 15, 17);
    dynRiLabel.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynRiLabel.setTouchable(false);
    if (!g_dataOK) dynRiLabel.setVisible(false);
    add(dynRiLabel);
    dynZhouLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_LBLZHOU));
    dynZhouLabel.setPosition(123, 6, 15, 17);
    dynZhouLabel.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynZhouLabel.setTouchable(false);
    if (!g_dataOK) dynZhouLabel.setVisible(false);
    add(dynZhouLabel);
    dynWeekdayCN.setTypedText(touchgfx::TypedText(T___SINGLEUSE_WEEKDAYCN));
    dynWeekdayCN.setPosition(136, 6, 20, 17);
    dynWeekdayCN.setColor(touchgfx::Color::getColorFromRGB(18, 1, 1));
    dynWeekdayCN.setTouchable(false);
    if (!g_dataOK) dynWeekdayCN.setVisible(false);
    add(dynWeekdayCN);

    // 天气动态显示
    if (!g_dataOK) { weatherIcon.setVisible(false); weatherText.setVisible(false); }
    dynWeatherDesc.setTypedText(touchgfx::TypedText(T___SINGLEUSE_WEATHERWILD));
    dynWeatherDesc.setPosition(327, 7, 40, 17);
    dynWeatherDesc.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynWeatherDesc.setTouchable(false);
    if (!g_dataOK) dynWeatherDesc.setVisible(false);
    add(dynWeatherDesc);
    dynTempNum.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TEMPNUM));
    dynTempNum.setPosition(367, 7, 20, 17);
    dynTempNum.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynTempNum.setTouchable(false);
    if (!g_dataOK) dynTempNum.setVisible(false);
    add(dynTempNum);
    dynDegLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_LBLC));
    dynDegLabel.setPosition(387, 7, 20, 17);
    dynDegLabel.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynDegLabel.setTouchable(false);
    if (!g_dataOK) dynDegLabel.setVisible(false);
    add(dynDegLabel);

    if (!g_dataOK) batteryText.setVisible(false);
    dynBatteryText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TEMPNUM));
    dynBatteryText.setPosition(443, 7, 35, 17);
    dynBatteryText.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynBatteryText.setTouchable(false);
    add(dynBatteryText);

    updateBatteryDisplay();

    focusBtn.setAction(focusBtnClickedCallback);
    sleepBtn.setAction(sleepBtnClickedCallback);
    moreBtn.setAction(moreBtnClickedCallback);
}

void HomeScreenView::tearDownScreen()
{
    HomeScreenViewBase::tearDownScreen();
}

void HomeScreenView::handleTimeDisplayTick()
{
    /* 每 30 帧检查一次（约 0.5 秒），避免每帧都 invalidate */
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

void HomeScreenView::onFocusBtnClicked(const touchgfx::AbstractButton& btn)
{
    // dbg_cb("[CB] FocusBtn\r\n");
    application().gotoHomeScreen_1ScreenNoTransition();
}

void HomeScreenView::onSleepBtnClicked(const touchgfx::AbstractButton& btn)
{
    // dbg_cb("[CB] SleepBtn\r\n");
    application().gotoHomeScreen_2ScreenNoTransition();
}

void HomeScreenView::onMoreBtnClicked(const touchgfx::AbstractButton& btn)
{
    // dbg_cb("[CB] MoreBtn -> Screen1\r\n");
    application().gotoScreen1ScreenNoTransition();
}

void HomeScreenView::updateDateWeather()
{
    static const uint16_t WD_CH[] = {0x4E00,0x4E8C,0x4E09,0x56DB,0x4E94,0x516D,0x65E5};

    int mo = presenter->getModel()->getSimMonth();
    int dy = presenter->getModel()->getSimDay();
    int wd = presenter->getModel()->getSimWeekday();

    /* 日期变化时才刷新 (OneNET 数据到达后) */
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
        dynYueLabel.setX(mo >= 10 ? 82 : 76);
        dynYueLabel.setVisible(true);
        dynYueLabel.invalidate();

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

    /* 天气变化时才刷新 */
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

        tempNumBuf[0] = (temp >= 10) ? ('0' + temp / 10) : 0;
        tempNumBuf[1] = '0' + temp % 10;
        tempNumBuf[2] = 0;
        dynTempNum.setWildcard1(tempNumBuf);
        dynTempNum.setVisible(true);
        dynTempNum.invalidate();
        dynDegLabel.setVisible(true);
        dynDegLabel.invalidate();
    }
}

void HomeScreenView::updateBatteryDisplay()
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
