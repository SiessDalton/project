#ifndef MODEL_HPP
#define MODEL_HPP

#include <stdint.h>

class ModelListener;

class Model
{
public:
    Model();

    void bind(ModelListener* listener)
    {
        modelListener = listener;
    }

    void tick();

    // Focus timer minute value
    int16_t getFocusMinute() const { return focusMinute; }
    void setFocusMinute(int16_t minute) { focusMinute = minute; }

    // 定时器暂停状态 (跨屏幕保持)
    bool     isTimerPaused() const { return timerPaused; }
    uint16_t getTimerPausedMin() const { return timerPausedMin; }
    uint16_t getTimerPausedSec() const { return timerPausedSec; }
    uint16_t getTimerSavedMin() const { return timerSavedMin; }
    void saveTimerState(uint16_t min, uint16_t sec, uint16_t savedMin)
    {
        timerPaused = true;
        timerPausedMin = min;
        timerPausedSec = sec;
        timerSavedMin = savedMin;
    }
    void clearTimerState() { timerPaused = false; }

    // 自动亮度状态 (跨屏幕保持)
    bool isAutoBrightEnabled() const { return autoBrightEnabled; }
    void setAutoBrightEnabled(bool en) { autoBrightEnabled = en; }

    // 坐姿识别/疲劳检测状态 (跨屏幕保持)
    bool isPostureEnabled() const { return postureEnabled; }
    void setPostureEnabled(bool en) { postureEnabled = en; }
    bool isFatigueEnabled() const { return fatigueEnabled; }
    void setFatigueEnabled(bool en) { fatigueEnabled = en; }

    // ESP32 网络时间
    int getNetworkHour() const;
    int getNetworkMinute() const;
    int getNetworkYear() const;
    int getNetworkMonth() const;
    int getNetworkDay() const;
    int getNetworkWeekday() const;
    void setNetworkTime(int h, int m);
    void setNetworkDate(int y, int mo, int d, int wd);

    // 日期拆分: 月、日、星期
    int getSimMonth() const;
    int getSimDay() const;
    int getSimWeekday() const;
    // 天气描述 (中文)
    void getWeatherDesc(uint16_t* buf, int maxLen) const;
    // 温度
    int getSimTemp() const;
    // 模拟 tick
    uint32_t getSimTick() const { return simTick; }
    // Screen2 传感器模拟
    float getSimTempValue() const;
    int getSimGas() const;
    int getSimHumidity() const;
    int getSimStatus() const;  // 0=安全 1=警告 2=危险

    // 电池电量 (PC4 ADC)
    int getBatteryPercentage() const;
    float getBatteryVoltage() const;

protected:
    ModelListener* modelListener;

private:
    int16_t focusMinute;  // Current focus minute value
    bool     timerPaused;       // 定时器是否处于暂停状态
    uint16_t timerPausedMin;    // 暂停时剩余分钟
    uint16_t timerPausedSec;    // 暂停时剩余秒数
    uint16_t timerSavedMin;     // 原始设定分钟数
    bool     autoBrightEnabled; // 自动亮度开关状态
    bool     postureEnabled;    // 坐姿识别开关状态
    bool     fatigueEnabled;    // 疲劳检测开关状态
    int networkHour;
    int networkMinute;
    int networkYear, networkMonth, networkDay, networkWeekday;
    mutable uint32_t simTick;  // 模拟器用：帧计数器
};

#endif // MODEL_HPP
