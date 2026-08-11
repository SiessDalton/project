#include <gui/common/FrontendApplication.hpp>
#include <gui/common/FrontendHeap.hpp>
#include <touchgfx/transitions/NoTransition.hpp>

#include <gui/homescreen_screen/HomeScreenView.hpp>
#include <gui/homescreen_screen/HomeScreenPresenter.hpp>
#include <gui/homescreen_1_screen/HomeScreen_1View.hpp>
#include <gui/homescreen_1_screen/HomeScreen_1Presenter.hpp>
#include <gui/homescreen_2_screen/HomeScreen_2View.hpp>
#include <gui/homescreen_2_screen/HomeScreen_2Presenter.hpp>
#include <gui/screen1_screen/Screen1View.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>
#include <gui/screen2_screen/Screen2View.hpp>
#include <gui/screen2_screen/Screen2Presenter.hpp>
#include <gui/screen3_screen/Screen3View.hpp>
#include <gui/screen3_screen/Screen3Presenter.hpp>

#ifndef SIMULATOR
extern "C" {
#include "./BSP/ASRPRO/ASRPRO.h"  /* 天问ASRPRO语音模块驱动 */
#include "./BSP/BH1750/BH1750.h"  /* BH1750亮度控制 */
#include "./BSP/OpenMV/openmv.h"   /* OpenMV健康检测 */
// #include "usart.h"
}
// #define APP_LOG(s) HAL_UART_Transmit(&huart1, (uint8_t*)(s), sizeof(s)-1, 200)
#endif

/* 全局指针, 供C回调函数访问FrontendApplication */
static FrontendApplication* g_pApp = NULL;

/* 语音指令标志: 进入专注模式时自动开始倒计时 */
volatile uint8_t g_voice_auto_start_timer = 0;

FrontendApplication::FrontendApplication(Model& m, FrontendHeap& heap)
    : FrontendApplicationBase(m, heap)
{
    g_pApp = this;
}

// HomeScreen -> HomeScreen_1 (专注模式)
void FrontendApplication::gotoHomeScreen_1ScreenNoTransition()
{
    transitionCallbackUser = touchgfx::Callback<FrontendApplication>(this, &FrontendApplication::gotoHomeScreen_1ScreenNoTransitionImpl);
    pendingScreenTransitionCallback = &transitionCallbackUser;
// #ifndef SIMULATOR
//     APP_LOG("[APP] gotoHomeScreen_1 set pending\r\n");
// #endif
}

void FrontendApplication::gotoHomeScreen_1ScreenNoTransitionImpl()
{
    // APP_LOG("[APP] gotoHomeScreen_1 Impl EXECUTING!\r\n");
    touchgfx::makeTransition<HomeScreen_1View, HomeScreen_1Presenter, touchgfx::NoTransition, Model>(
        &currentScreen, &currentPresenter, frontendHeap, &currentTransition, &model);
    // APP_LOG("[APP] gotoHomeScreen_1 Impl DONE\r\n");
}

// HomeScreen -> HomeScreen_2 (助眠模式)
void FrontendApplication::gotoHomeScreen_2ScreenNoTransition()
{
    transitionCallbackUser = touchgfx::Callback<FrontendApplication>(this, &FrontendApplication::gotoHomeScreen_2ScreenNoTransitionImpl);
    pendingScreenTransitionCallback = &transitionCallbackUser;
}

void FrontendApplication::gotoHomeScreen_2ScreenNoTransitionImpl()
{
    touchgfx::makeTransition<HomeScreen_2View, HomeScreen_2Presenter, touchgfx::NoTransition, Model>(
        &currentScreen, &currentPresenter, frontendHeap, &currentTransition, &model);
}

// HomeScreen_1/HomeScreen_2 -> HomeScreen (返回主页)
void FrontendApplication::gotoHomeScreenScreenNoTransition()
{
    transitionCallbackUser = touchgfx::Callback<FrontendApplication>(this, &FrontendApplication::gotoHomeScreenScreenNoTransitionImpl);
    pendingScreenTransitionCallback = &transitionCallbackUser;
}

void FrontendApplication::gotoHomeScreenScreenNoTransitionImpl()
{
    touchgfx::makeTransition<HomeScreenView, HomeScreenPresenter, touchgfx::NoTransition, Model>(
        &currentScreen, &currentPresenter, frontendHeap, &currentTransition, &model);
}

// HomeScreen -> Screen1
void FrontendApplication::gotoScreen1ScreenNoTransition()
{
    transitionCallbackUser = touchgfx::Callback<FrontendApplication>(this, &FrontendApplication::gotoScreen1ScreenNoTransitionImpl);
    pendingScreenTransitionCallback = &transitionCallbackUser;
}

void FrontendApplication::gotoScreen1ScreenNoTransitionImpl()
{
    touchgfx::makeTransition<Screen1View, Screen1Presenter, touchgfx::NoTransition, Model>(
        &currentScreen, &currentPresenter, frontendHeap, &currentTransition, &model);
}

// Screen1 -> Screen2
void FrontendApplication::gotoScreen2ScreenNoTransition()
{
    transitionCallbackUser = touchgfx::Callback<FrontendApplication>(this, &FrontendApplication::gotoScreen2ScreenNoTransitionImpl);
    pendingScreenTransitionCallback = &transitionCallbackUser;
}

void FrontendApplication::gotoScreen2ScreenNoTransitionImpl()
{
    touchgfx::makeTransition<Screen2View, Screen2Presenter, touchgfx::NoTransition, Model>(
        &currentScreen, &currentPresenter, frontendHeap, &currentTransition, &model);
}

// Screen1 -> Screen3 (健康检测)
void FrontendApplication::gotoScreen3ScreenNoTransition()
{
    transitionCallbackUser = touchgfx::Callback<FrontendApplication>(this, &FrontendApplication::gotoScreen3ScreenNoTransitionImpl);
    pendingScreenTransitionCallback = &transitionCallbackUser;
}

void FrontendApplication::gotoScreen3ScreenNoTransitionImpl()
{
    touchgfx::makeTransition<Screen3View, Screen3Presenter, touchgfx::NoTransition, Model>(
        &currentScreen, &currentPresenter, frontendHeap, &currentTransition, &model);
}

// 自动亮度语音/云端控制 (直接生效, 不跳转页面)
void FrontendApplication::setAutoBright(bool on)
{
    model.setAutoBrightEnabled(on);
#ifndef SIMULATOR
    extern volatile uint8_t bh1750_auto_enabled;
    extern osThreadId_t bh1750TaskHandle;
    extern osThreadId_t backlightTaskHandle;
    extern const osThreadAttr_t bh1750Task_attributes;
    extern const osThreadAttr_t backlightTask_attributes;

    if (on)
    {
        /* 创建 BH1750 + PWM 任务 (如果已被终止则重建) */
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

// 健康检测语音控制 (直接生效, 不跳转页面)
void FrontendApplication::setHealthToggle(bool isPosture, bool on)
{
#ifndef SIMULATOR
    if (isPosture)
    {
        // 坐姿识别
        model.setPostureEnabled(on);
        if (on)
        {
            model.setFatigueEnabled(false);
            OpenMV_PostureOn();
        }
        else
        {
            OpenMV_TrackMode();
        }
    }
    else
    {
        // 疲劳检测
        model.setFatigueEnabled(on);
        if (on)
        {
            model.setPostureEnabled(false);
            OpenMV_FatigueOn();
        }
        else
        {
            OpenMV_TrackMode();
        }
    }
#endif
}

/* ======================== 语音导航回调 (C接口, 供ASRPRO任务调用) ======================== */

#ifndef SIMULATOR
/**
 * @brief  ASRPRO屏幕命令回调函数
 * @note   在ASRPRO FreeRTOS任务中被调用, 通过pendingScreenTransitionCallback触发界面切换
 *         pendingScreenTransitionCallback是TouchGFX提供的线程安全机制
 * @param  cmd: 屏幕导航命令
 */
extern "C" void ASRPRO_ScreenCmd_Handler(ASRPRO_ScreenCmd_t cmd)
{
    // APP_LOG("[APP] CB cmd=");
    // char dbg = '0' + (uint8_t)cmd;
    // HAL_UART_Transmit(&huart1, (uint8_t*)&dbg, 1, 200);
    // APP_LOG("\r\n");

    if (g_pApp == NULL) { /* APP_LOG("[APP] NULL!\r\n"); */ return; }

    switch (cmd)
    {
        case ASRPRO_SCREEN_CMD_HOME:
            // APP_LOG("[APP] -> HOME\r\n");
            g_pApp->gotoHomeScreenScreenNoTransition();
            break;
        case ASRPRO_SCREEN_CMD_STUDY:
            // APP_LOG("[APP] -> STUDY\r\n");
            g_pApp->gotoHomeScreen_1ScreenNoTransition();
            break;
        case ASRPRO_SCREEN_CMD_SLEEP:
            g_pApp->gotoHomeScreen_2ScreenNoTransition();
            break;
        case ASRPRO_SCREEN_CMD_TIMER:
            g_voice_auto_start_timer = 1;
            g_pApp->gotoHomeScreen_1ScreenNoTransition();
            break;
        case ASRPRO_SCREEN_CMD_MORE:
            g_pApp->gotoScreen1ScreenNoTransition();
            break;
        case ASRPRO_SCREEN_CMD_TEMP:
            g_pApp->gotoScreen2ScreenNoTransition();
            break;
        case ASRPRO_SCREEN_CMD_BRON:
            g_pApp->setAutoBright(true);
            break;
        case ASRPRO_SCREEN_CMD_BROF:
            g_pApp->setAutoBright(false);
            break;
        case ASRPRO_SCREEN_CMD_HLTH:
            g_pApp->gotoScreen3ScreenNoTransition();
            break;
        case ASRPRO_SCREEN_CMD_PTON:
            g_pApp->setHealthToggle(true, true);
            break;
        case ASRPRO_SCREEN_CMD_PTOF:
            g_pApp->setHealthToggle(true, false);
            break;
        case ASRPRO_SCREEN_CMD_FTON:
            g_pApp->setHealthToggle(false, true);
            break;
        case ASRPRO_SCREEN_CMD_FTOF:
            g_pApp->setHealthToggle(false, false);
            break;
        default:
            break;
    }
}
#endif
