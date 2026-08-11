#include <gui/screen3_screen/Screen3View.hpp>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/Color.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <string.h>

#ifndef SIMULATOR
extern "C" {
#include "./BSP/OpenMV/openmv.h"
}
#endif

static const uint16_t DASH[]      = {0x2014, 0x2014, 0};
static const uint16_t POSTURE0[]  = {0x6B63, 0x5E38, 0,0,0,0};           // 正常
static const uint16_t POSTURE1[]  = {0x9A7C, 0x80CC, 0,0,0,0};           // 驼背
static const uint16_t POSTURE2[]  = {0x8DDD, 0x79BB, 0x8FC7, 0x8FD1, 0,0}; // 距离过近
static const uint16_t POSTURE3[]  = {0x8DDD, 0x79BB, 0x8FC7, 0x8FDC, 0,0}; // 距离过远
static const uint16_t* const POSTURE[] = {POSTURE0, POSTURE1, POSTURE2, POSTURE3};

static const uint16_t FATIGUE0[]  = {0x6E05, 0x9192, 0,0,0,0};          // 清醒 (0x00)
static const uint16_t FATIGUE1[]  = {0x75B2, 0x52B3, 0,0,0,0};          // 疲劳 (0x01)
static const uint16_t FATIGUE2[]  = {0x7761, 0x7720, 0,0,0,0};          // 睡眠 (0x02)
static const uint16_t* const FATIGUE[] = {FATIGUE0, FATIGUE1, FATIGUE2};

Screen3View::Screen3View()
    : btnBackHomeClickedCallback(this, &Screen3View::onBtnBackHomeClicked),
      btnBackMoreClickedCallback(this, &Screen3View::onBtnBackMoreClicked),
      postureToggleClickedCallback(this, &Screen3View::onPostureToggled),
      fatigueToggleClickedCallback(this, &Screen3View::onFatigueToggled),
      displayTick(0),
      lastToggleTick(0)
{

}

void Screen3View::setupScreen()
{
    Screen3ViewBase::setupScreen();

    btnBackHome.setAction(btnBackHomeClickedCallback);
    btnBackMore.setAction(btnBackMoreClickedCallback);
    postureToggle.setAction(postureToggleClickedCallback);
    fatigueToggle.setAction(fatigueToggleClickedCallback);

    // 坐姿动态文本
    postureValueText.setVisible(false);
    dynPostureText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_POSTUREWILD));
    dynPostureText.setPosition(266, 96, 60, 17);
    dynPostureText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynPostureText.setTouchable(false);
    add(dynPostureText);
    memcpy(postureBuf, DASH, sizeof(postureBuf));
    dynPostureText.setWildcard1(postureBuf);
    dynPostureText.invalidate();

    // 疲劳动态文本
    fatigueValueText.setVisible(false);
    dynFatigueText.setTypedText(touchgfx::TypedText(T___SINGLEUSE_FATIGUEWILD));
    dynFatigueText.setPosition(266, 211, 60, 17);
    dynFatigueText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    dynFatigueText.setTouchable(false);
    add(dynFatigueText);
    memcpy(fatigueBuf, DASH, sizeof(fatigueBuf));
    dynFatigueText.setWildcard1(fatigueBuf);
    dynFatigueText.invalidate();
}

void Screen3View::tearDownScreen()
{
    Screen3ViewBase::tearDownScreen();
}

void Screen3View::onBtnBackHomeClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoHomeScreenScreenNoTransition();
}

void Screen3View::onBtnBackMoreClicked(const touchgfx::AbstractButton& btn)
{
    application().gotoScreen1ScreenNoTransition();
}

void Screen3View::onPostureToggled(const touchgfx::AbstractButton& btn)
{
    /* 防抖: 500ms 内忽略重复触发 */
    uint32_t now = osKernelGetTickCount();
    if (now - lastToggleTick < 500) return;
    lastToggleTick = now;

    bool on = postureToggle.getState();
    presenter->getModel()->setPostureEnabled(on);
    if (on)
    {
        presenter->getModel()->setFatigueEnabled(false);
        fatigueToggle.forceState(false);
        fatigueToggle.invalidate();
        memcpy(fatigueBuf, DASH, sizeof(fatigueBuf));
        dynFatigueText.setWildcard1(fatigueBuf);
        dynFatigueText.invalidate();
        memcpy(postureBuf, POSTURE1, sizeof(postureBuf));
        dynPostureText.setWildcard1(postureBuf);
        dynPostureText.invalidate();
#ifndef SIMULATOR
        OpenMV_SendCmd(OPENMV_CMD_POSTURE);
#endif
    }
    else
    {
#ifndef SIMULATOR
        OpenMV_SendCmd(OPENMV_CMD_TRACK);
#endif
        memcpy(postureBuf, DASH, sizeof(postureBuf));
        dynPostureText.setWildcard1(postureBuf);
        dynPostureText.invalidate();
    }
}

void Screen3View::onFatigueToggled(const touchgfx::AbstractButton& btn)
{
    /* 防抖: 500ms 内忽略重复触发 */
    uint32_t now = osKernelGetTickCount();
    if (now - lastToggleTick < 500) return;
    lastToggleTick = now;

    bool on = fatigueToggle.getState();
    presenter->getModel()->setFatigueEnabled(on);
    if (on)
    {
        presenter->getModel()->setPostureEnabled(false);
        postureToggle.forceState(false);
        postureToggle.invalidate();
        memcpy(postureBuf, DASH, sizeof(postureBuf));
        dynPostureText.setWildcard1(postureBuf);
        dynPostureText.invalidate();
        memcpy(fatigueBuf, FATIGUE2, sizeof(fatigueBuf));
        dynFatigueText.setWildcard1(fatigueBuf);
        dynFatigueText.invalidate();
#ifndef SIMULATOR
        OpenMV_SendCmd(OPENMV_CMD_FATIGUE);
#endif
    }
    else
    {
#ifndef SIMULATOR
        OpenMV_SendCmd(OPENMV_CMD_TRACK);
#endif
        memcpy(fatigueBuf, DASH, sizeof(fatigueBuf));
        dynFatigueText.setWildcard1(fatigueBuf);
        dynFatigueText.invalidate();
    }
}

void Screen3View::handleDisplayTick()
{
#ifndef SIMULATOR
    OpenMV_ParseResult();

    OpenMV_Result_t *res = OpenMV_GetResult();
    if (!res->updated) return;
    res->updated = 0;

    /* 更新坐姿文本 */
    if (presenter->getModel()->isPostureEnabled())
    {
        uint8_t ps = res->posture_state;
        if (ps <= 3)
        {
            memcpy(postureBuf, POSTURE[ps], sizeof(postureBuf));
            dynPostureText.setWildcard1(postureBuf);
            dynPostureText.invalidate();
        }
    }

    /* 更新疲劳文本 (0x00=清醒, 0x01=疲劳, 0x02=睡眠) */
    if (presenter->getModel()->isFatigueEnabled())
    {
        uint8_t fs = res->fatigue_state;
        if (fs <= 2)
        {
            memcpy(fatigueBuf, FATIGUE[fs], sizeof(fatigueBuf));
            dynFatigueText.setWildcard1(fatigueBuf);
            dynFatigueText.invalidate();
        }
    }
#endif
}

void Screen3View::setPostureState(bool on)
{
    postureToggle.forceState(on);
    postureToggle.invalidate();
    if (on) {
        /* 开启坐姿, 清除疲劳显示 */
        memcpy(fatigueBuf, DASH, sizeof(fatigueBuf));
        dynFatigueText.setWildcard1(fatigueBuf);
        dynFatigueText.invalidate();
    } else {
        /* 关闭坐姿, 清除坐姿显示 */
        memcpy(postureBuf, DASH, sizeof(postureBuf));
        dynPostureText.setWildcard1(postureBuf);
        dynPostureText.invalidate();
    }
}

void Screen3View::setFatigueState(bool on)
{
    fatigueToggle.forceState(on);
    fatigueToggle.invalidate();
    if (on) {
        /* 开启疲劳, 清除坐姿显示 */
        memcpy(postureBuf, DASH, sizeof(postureBuf));
        dynPostureText.setWildcard1(postureBuf);
        dynPostureText.invalidate();
    } else {
        /* 关闭疲劳, 清除疲劳显示 */
        memcpy(fatigueBuf, DASH, sizeof(fatigueBuf));
        dynFatigueText.setWildcard1(fatigueBuf);
        dynFatigueText.invalidate();
    }
}
