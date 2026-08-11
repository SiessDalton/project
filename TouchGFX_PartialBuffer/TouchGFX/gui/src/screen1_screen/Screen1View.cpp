#include <gui/screen1_screen/Screen1View.hpp>
#include <gui/common/FrontendApplication.hpp>

#ifndef SIMULATOR
extern "C" {
#include "./BSP/BH1750/BH1750.h"
#include "./BSP/OpenMV/openmv.h"
}
#endif

Screen1View::Screen1View()
    : tempDetailBtnClickedCallback(this, &Screen1View::onTempDetailBtnClicked),
      btnBackHomeClickedCallback(this, &Screen1View::onBtnBackHomeClicked),
      btnFocusModeClickedCallback(this, &Screen1View::onBtnFocusModeClicked),
      btnSleepModeClickedCallback(this, &Screen1View::onBtnSleepModeClicked),
      autoBrightToggledCallback(this, &Screen1View::onAutoBrightToggled),
      healthBtnClickedCallback(this, &Screen1View::onHealthBtnClicked)
{

}

void Screen1View::setupScreen()
{
    Screen1ViewBase::setupScreen();

    tempDetailBtn.setAction(tempDetailBtnClickedCallback);
    btnBackHome.setAction(btnBackHomeClickedCallback);
    btnFocusMode.setAction(btnFocusModeClickedCallback);
    btnSleepMode.setAction(btnSleepModeClickedCallback);
    autoBrightToggle.setAction(autoBrightToggledCallback);
    healthBtn.setAction(healthBtnClickedCallback);
}

void Screen1View::tearDownScreen()
{
    Screen1ViewBase::tearDownScreen();
}

void Screen1View::onTempDetailBtnClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoScreen2ScreenNoTransition();
}

void Screen1View::onBtnBackHomeClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoHomeScreenScreenNoTransition();
}

void Screen1View::onBtnFocusModeClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoHomeScreen_1ScreenNoTransition();
}

void Screen1View::onBtnSleepModeClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoHomeScreen_2ScreenNoTransition();
}

void Screen1View::onHealthBtnClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoScreen3ScreenNoTransition();
}

void Screen1View::onAutoBrightToggled(const touchgfx::AbstractButton& btn)
{
    bool on = autoBrightToggle.getState();
    presenter->getModel()->setAutoBrightEnabled(on);
#ifndef SIMULATOR
    extern osThreadId_t bh1750TaskHandle;
    extern osThreadId_t backlightTaskHandle;
    extern const osThreadAttr_t bh1750Task_attributes;
    extern const osThreadAttr_t backlightTask_attributes;
    extern UART_HandleTypeDef huart1;

    if (on)
    {
        /* 按需创建 BH1750 + 背光 PWM 任务 */
        if (bh1750TaskHandle == NULL)
        {
            bh1750TaskHandle = osThreadNew(StartBH1750Task, NULL, &bh1750Task_attributes);
            backlightTaskHandle = osThreadNew(StartBacklightPWMTask, NULL, &backlightTask_attributes);
            // HAL_UART_Transmit(&huart1, (uint8_t*)"[AutoBright] Tasks created\r\n", 27, 200);
        }
        extern volatile uint8_t bh1750_auto_enabled;
        bh1750_auto_enabled = 1;
    }
    else
    {
        /* 关闭任务, 恢复高电平 */
        extern volatile uint8_t bh1750_auto_enabled;
        bh1750_auto_enabled = 0;
        if (bh1750TaskHandle != NULL)
        {
            osThreadTerminate(bh1750TaskHandle);
            osThreadTerminate(backlightTaskHandle);
            bh1750TaskHandle = NULL;
            backlightTaskHandle = NULL;
        }
        HAL_GPIO_WritePin(LCD_LED_GPIO_Port, LCD_LED_Pin, GPIO_PIN_SET);
    }
#endif
}


void Screen1View::setAutoBrightState(bool on)
{
    autoBrightToggle.forceState(on);
    autoBrightToggle.invalidate();

#ifndef SIMULATOR
    extern volatile uint8_t bh1750_auto_enabled;
    extern osThreadId_t bh1750TaskHandle;
    extern osThreadId_t backlightTaskHandle;
    extern const osThreadAttr_t bh1750Task_attributes;
    extern const osThreadAttr_t backlightTask_attributes;

    if (on)
    {
        if (bh1750TaskHandle == NULL)
        {
            bh1750TaskHandle = osThreadNew(StartBH1750Task, NULL, &bh1750Task_attributes);
            backlightTaskHandle = osThreadNew(StartBacklightPWMTask, NULL, &backlightTask_attributes);
        }
        bh1750_auto_enabled = 1;
    }
    else
    {
        bh1750_auto_enabled = 0;
        LCD_SetBrightness(100);
    }
#endif
}
