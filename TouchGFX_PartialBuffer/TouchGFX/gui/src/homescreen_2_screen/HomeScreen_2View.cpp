#include <gui/homescreen_2_screen/HomeScreen_2View.hpp>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/Color.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <stdio.h>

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

HomeScreen_2View::HomeScreen_2View()
    : sleepPlayBtnClickedCallback(this, &HomeScreen_2View::onSleepPlayBtnClicked),
      sleepStopBtnClickedCallback(this, &HomeScreen_2View::onSleepStopBtnClicked),
      toggleBtnClickedCallback(this, &HomeScreen_2View::onToggleBtnClicked),
      returnBtnClickedCallback(this, &HomeScreen_2View::onReturnBtnClicked)
{

}

void HomeScreen_2View::setupScreen()
{
    HomeScreen_2ViewBase::setupScreen();

    // ---- 网络时间实时显示 (ESP32 SNTP) ----
    // 隐藏静态 sleepSubtitleText，用动态 wildcard 覆盖
    sleepSubtitleText.setVisible(false);

    dynHourText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMEHOUR));
    dynHourText.setPosition(210, 79, 25, 15);
    dynHourText.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynHourText.setTouchable(false);
    add(dynHourText);

    dynColonText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMECOLON));
    dynColonText.setPosition(235, 79, 10, 15);
    dynColonText.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynColonText.setTouchable(false);
    add(dynColonText);

    dynMinText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TIMEMIN));
    dynMinText.setPosition(245, 79, 25, 15);
    dynMinText.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    dynMinText.setTouchable(false);
    add(dynMinText);

    int h = presenter->getModel()->getNetworkHour();
    int m = presenter->getModel()->getNetworkMinute();
    hourBuf[0] = (touchgfx::Unicode::UnicodeChar)('0' + h / 10);
    hourBuf[1] = (touchgfx::Unicode::UnicodeChar)('0' + h % 10);
    hourBuf[2] = 0;
    dynHourText.setWildcard1(hourBuf);
    dynHourText.invalidate();
    minBuf[0] = (touchgfx::Unicode::UnicodeChar)('0' + m / 10);
    minBuf[1] = (touchgfx::Unicode::UnicodeChar)('0' + m % 10);
    minBuf[2] = 0;
    dynMinText.setWildcard1(minBuf);
    dynMinText.invalidate();

    sleepPlayBtn.setAction(sleepPlayBtnClickedCallback);
    sleepStopBtn.setAction(sleepStopBtnClickedCallback);
    toggleButton1.setAction(toggleBtnClickedCallback);
    toggleButton2.setAction(toggleBtnClickedCallback);
    toggleButton3.setAction(toggleBtnClickedCallback);
    toggleButton4.setAction(toggleBtnClickedCallback);
    toggleButton5.setAction(toggleBtnClickedCallback);
    button1.setAction(returnBtnClickedCallback);
}

void HomeScreen_2View::tearDownScreen()
{
    HomeScreen_2ViewBase::tearDownScreen();
}

void HomeScreen_2View::handleTimeDisplayTick()
{
    int h = presenter->getModel()->getNetworkHour();
    int m = presenter->getModel()->getNetworkMinute();
    hourBuf[0] = (touchgfx::Unicode::UnicodeChar)('0' + h / 10);
    hourBuf[1] = (touchgfx::Unicode::UnicodeChar)('0' + h % 10);
    hourBuf[2] = 0;
    dynHourText.setWildcard1(hourBuf);
    dynHourText.invalidate();
    minBuf[0] = (touchgfx::Unicode::UnicodeChar)('0' + m / 10);
    minBuf[1] = (touchgfx::Unicode::UnicodeChar)('0' + m % 10);
    minBuf[2] = 0;
    dynMinText.setWildcard1(minBuf);
    dynMinText.invalidate();
}

void HomeScreen_2View::onSleepPlayBtnClicked(const touchgfx::AbstractButton& btn)
{
    /* 根据选中的 toggle 确定 playid */
    uint16_t playid = 0;
    if (toggleButton1.getState())      playid = 10008;  // 白噪声
    else if (toggleButton2.getState()) playid = 10013;  // 粉噪声
    else if (toggleButton3.getState()) playid = 10016;  // 雨声
    else if (toggleButton4.getState()) playid = 10014;  // 海浪
    else if (toggleButton5.getState()) playid = 10015;  // 壁炉

    if (playid == 0) return;  // 未选中任何 toggle

#ifndef SIMULATOR
    extern UART_HandleTypeDef huart3;
    char cmd[32];
    int len = snprintf(cmd, sizeof(cmd), "PLAY:%u\n", playid);
    if (len > 0 && len < (int)sizeof(cmd))
    {
        HAL_UART_Transmit(&huart3, (uint8_t*)cmd, len, 500);
    }
#else
    (void)playid;
#endif
}

void HomeScreen_2View::onSleepStopBtnClicked(const touchgfx::AbstractButton& btn)
{
#ifndef SIMULATOR
    extern UART_HandleTypeDef huart3;
    const char *stop = "STOP\n";
    HAL_UART_Transmit(&huart3, (uint8_t*)stop, 5, 500);
#endif
}

void HomeScreen_2View::onToggleBtnClicked(const touchgfx::AbstractButton& btn)
{
    // dbg_cb("[CB] ToggleBtn\r\n");
    if (&btn == &toggleButton1) {
        toggleButton2.forceState(false); toggleButton2.invalidate();
        toggleButton3.forceState(false); toggleButton3.invalidate();
        toggleButton4.forceState(false); toggleButton4.invalidate();
        toggleButton5.forceState(false); toggleButton5.invalidate();
    } else if (&btn == &toggleButton2) {
        toggleButton1.forceState(false); toggleButton1.invalidate();
        toggleButton3.forceState(false); toggleButton3.invalidate();
        toggleButton4.forceState(false); toggleButton4.invalidate();
        toggleButton5.forceState(false); toggleButton5.invalidate();
    } else if (&btn == &toggleButton3) {
        toggleButton1.forceState(false); toggleButton1.invalidate();
        toggleButton2.forceState(false); toggleButton2.invalidate();
        toggleButton4.forceState(false); toggleButton4.invalidate();
        toggleButton5.forceState(false); toggleButton5.invalidate();
    } else if (&btn == &toggleButton4) {
        toggleButton1.forceState(false); toggleButton1.invalidate();
        toggleButton2.forceState(false); toggleButton2.invalidate();
        toggleButton3.forceState(false); toggleButton3.invalidate();
        toggleButton5.forceState(false); toggleButton5.invalidate();
    } else if (&btn == &toggleButton5) {
        toggleButton1.forceState(false); toggleButton1.invalidate();
        toggleButton2.forceState(false); toggleButton2.invalidate();
        toggleButton3.forceState(false); toggleButton3.invalidate();
        toggleButton4.forceState(false); toggleButton4.invalidate();
    }
}

void HomeScreen_2View::onReturnBtnClicked(const touchgfx::AbstractButton& btn)
{
    // dbg_cb("[CB] SleepReturn\r\n");
    application().gotoHomeScreenScreenNoTransition();
}
