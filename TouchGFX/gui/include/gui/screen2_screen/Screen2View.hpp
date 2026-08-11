#ifndef SCREEN2VIEW_HPP
#define SCREEN2VIEW_HPP

#include <gui_generated/screen2_screen/Screen2ViewBase.hpp>
#include <gui/screen2_screen/Screen2Presenter.hpp>
#include <touchgfx/widgets/TextAreaWithWildcard.hpp>

class Screen2View : public Screen2ViewBase
{
public:
    Screen2View();
    virtual ~Screen2View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    void handleSensorTick();
protected:
    void onBtnBackHomeClicked(const touchgfx::AbstractButton& btn);
    void onBtnBackMoreClicked(const touchgfx::AbstractButton& btn);

    touchgfx::Callback<Screen2View, const touchgfx::AbstractButton&> btnBackHomeClickedCallback;
    touchgfx::Callback<Screen2View, const touchgfx::AbstractButton&> btnBackMoreClickedCallback;
    touchgfx::Callback<Screen2View, const touchgfx::AbstractButton&> refreshClickedCallback;
    void onRefreshClicked(const touchgfx::AbstractButton& btn);

    // 动态通配符组件
    touchgfx::TextAreaWithOneWildcard dynTempText;
    touchgfx::TextAreaWithOneWildcard dynGasText;
    touchgfx::TextAreaWithOneWildcard dynHumText;
    touchgfx::TextAreaWithOneWildcard dynStatusText;

    static const uint16_t BUF_SZ = 16;
    touchgfx::Unicode::UnicodeChar tempBuf[BUF_SZ];
    touchgfx::Unicode::UnicodeChar gasBuf[BUF_SZ];
    touchgfx::Unicode::UnicodeChar humBuf[BUF_SZ];
    touchgfx::Unicode::UnicodeChar statusBuf[8];

    uint16_t sensorTick;
    float lastTemp;
    int lastGas, lastHum, lastStatus;

    void updateSensors();
};

#endif // SCREEN2VIEW_HPP
