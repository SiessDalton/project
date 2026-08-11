#include <gui/screen2_screen/Screen2View.hpp>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/Color.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <string.h>
#include <stdio.h>

Screen2View::Screen2View()
    : btnBackHomeClickedCallback(this, &Screen2View::onBtnBackHomeClicked),
      btnBackMoreClickedCallback(this, &Screen2View::onBtnBackMoreClicked),
      refreshClickedCallback(this, &Screen2View::onRefreshClicked),
      sensorTick(0), lastTemp(-999), lastGas(-1), lastHum(-1), lastStatus(-1)
{
}

void Screen2View::setupScreen()
{
    Screen2ViewBase::setupScreen();

    btnBackHome.setAction(btnBackHomeClickedCallback);
    btnBackMore.setAction(btnBackMoreClickedCallback);
    refresh.setAction(refreshClickedCallback);

    // 温度 (覆盖静态 tempValueText, Light 60px)
    tempValueText.setVisible(false);
    dynTempText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_TEMPWILD));
    dynTempText.setPosition(73, 112, 120, 60);
    dynTempText.setColor(touchgfx::Color::getColorFromRGB(250, 245, 245));
    dynTempText.setTouchable(false);
    add(dynTempText);

    // 湿度 (覆盖静态 humidityValueText, Light 14px)
    humidityValueText.setVisible(false);
    dynHumText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_HUMWILD));
    dynHumText.setPosition(322, 82, 60, 17);
    dynHumText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynHumText.setTouchable(false);
    add(dynHumText);

    // 气体 (覆盖静态 gasValueText, Light 14px)
    gasValueText.setVisible(false);
    dynGasText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_GASWILD));
    dynGasText.setPosition(322, 154, 60, 17);
    dynGasText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynGasText.setTouchable(false);
    add(dynGasText);

    // 状态 (覆盖静态 statusText, Light 12px)
    statusText.setVisible(false);
    dynStatusText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_STATUSWILD));
    dynStatusText.setPosition(267, 208, 96, 15);
    dynStatusText.setColor(touchgfx::Color::getColorFromRGB(245, 147, 147));
    dynStatusText.setTouchable(false);
    add(dynStatusText);

    updateSensors();
}

void Screen2View::tearDownScreen()
{
    Screen2ViewBase::tearDownScreen();
}

void Screen2View::onBtnBackHomeClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoHomeScreenScreenNoTransition();
}

void Screen2View::onBtnBackMoreClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoScreen1ScreenNoTransition();
}

void Screen2View::handleSensorTick()
{
    sensorTick++;
    if (sensorTick < 120) return;  // 60fps × 120 = 2秒
    sensorTick = 0;
    updateSensors();
}

void Screen2View::onRefreshClicked(const touchgfx::AbstractButton& btn)
{
    sensorTick = 0;
    updateSensors();
}

void Screen2View::updateSensors()
{
    float temp = presenter->getModel()->getSimTempValue();
    int gas = presenter->getModel()->getSimGas();
    int hum = presenter->getModel()->getSimHumidity();
    int status = presenter->getModel()->getSimStatus();

    // 温度 — 每次无条件刷新
    {
        char tmp[16];
        snprintf(tmp, sizeof(tmp), "%.1f", (double)temp);
        int i = 0;
        while (tmp[i] && i < BUF_SZ - 1) { tempBuf[i] = (uint16_t)tmp[i]; i++; }
        tempBuf[i] = 0;
        dynTempText.setWildcard1(tempBuf);
        dynTempText.invalidate();
    }

    // 湿度
    {
        int n = 0;
        if (hum >= 100) humBuf[n++] = '0' + hum / 100;
        if (hum >= 10)  humBuf[n++] = '0' + (hum / 10) % 10;
        humBuf[n++] = '0' + hum % 10;
        humBuf[n] = 0;
        dynHumText.setWildcard1(humBuf);
        dynHumText.invalidate();
    }

    // 气体
    {
        int n = 0;
        if (gas >= 100) gasBuf[n++] = '0' + gas / 100;
        if (gas >= 10)  gasBuf[n++] = '0' + (gas / 10) % 10;
        gasBuf[n++] = '0' + gas % 10;
        gasBuf[n] = 0;
        dynGasText.setWildcard1(gasBuf);
        dynGasText.invalidate();
    }

    // 状态 (颜色+文字)
    {
        static const uint16_t S_SAFE[]    = {0x5B89, 0x5168, 0};
        static const uint16_t S_WARN[]    = {0x8B66, 0x544A, 0};
        static const uint16_t S_DANGER[]  = {0x5371, 0x9669, 0};
        const uint16_t* txt;
        uint8_t r, g, b;
        switch (status) {
            case 0: txt = S_SAFE;   r = 100; g = 200; b = 100; break;
            case 1: txt = S_WARN;   r = 255; g = 200; b = 50;  break;
            case 2: txt = S_DANGER; r = 245; g = 100; b = 100; break;
            default: txt = S_SAFE;  r = 100; g = 200; b = 100; break;
        }
        memcpy(statusBuf, txt, sizeof(statusBuf));
        dynStatusText.setWildcard1(statusBuf);
        dynStatusText.setColor(touchgfx::Color::getColorFromRGB(r, g, b));
        dynStatusText.invalidate();
    }
}
