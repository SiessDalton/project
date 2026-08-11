#include <gui/model/Model.hpp>
#include <gui/model/ModelListener.hpp>

#ifndef SIMULATOR
extern "C" {
#include "ESP32C3.h"
#include "./BSP/Battery/bsp_battery.h"
}
extern "C" volatile float aht20_temperature;
extern "C" volatile float aht20_humidity;
extern "C" volatile uint16_t g_mq4_ppm;
extern "C" volatile float g_mq4_voltage;
#else
#include <ctime>
#include <touchgfx/Unicode.hpp>
#endif
#include <string.h>

Model::Model()
    : modelListener(0), focusMinute(25),
      timerPaused(false), timerPausedMin(0), timerPausedSec(0), timerSavedMin(25),
      autoBrightEnabled(false),
      postureEnabled(false),
      fatigueEnabled(false),
      networkHour(8), networkMinute(12),
      networkYear(2026), networkMonth(7), networkDay(2), networkWeekday(3),
      simTick(0)
{

}

void Model::tick()
{
    simTick++;
    if (modelListener)
    {
        modelListener->tick();
    }
}

// ============================================================
// ESP32 网络时间访问
// ============================================================

#ifndef SIMULATOR
int Model::getNetworkHour() const
{
    const ESP_DataStore_t* ds = ESP_GetDataStore();
    if (ds && ds->time_valid) return ds->time.hour;
    return networkHour;
}

int Model::getNetworkMinute() const
{
    const ESP_DataStore_t* ds = ESP_GetDataStore();
    if (ds && ds->time_valid) return ds->time.minute;
    return networkMinute;
}

int Model::getNetworkYear() const
{
    const ESP_DataStore_t* ds = ESP_GetDataStore();
    if (ds && ds->time_valid) return ds->time.year;
    return networkYear;
}

int Model::getNetworkMonth() const
{
    const ESP_DataStore_t* ds = ESP_GetDataStore();
    if (ds && ds->time_valid) return ds->time.month;
    return networkMonth;
}

int Model::getNetworkDay() const
{
    const ESP_DataStore_t* ds = ESP_GetDataStore();
    if (ds && ds->time_valid) return ds->time.day;
    return networkDay;
}

int Model::getNetworkWeekday() const
{
    const ESP_DataStore_t* ds = ESP_GetDataStore();
    if (ds && ds->time_valid) return ds->time.weekday;
    return networkWeekday;
}
#else
/* 模拟器：使用 PC 系统时间 */
static struct tm* sim_get_tm() { time_t t = time(NULL); return localtime(&t); }
int Model::getNetworkHour()   const { return sim_get_tm()->tm_hour; }
int Model::getNetworkMinute() const { return sim_get_tm()->tm_min; }
int Model::getNetworkYear()   const { return sim_get_tm()->tm_year + 1900; }
int Model::getNetworkMonth()  const { return sim_get_tm()->tm_mon + 1; }
int Model::getNetworkDay()    const { return sim_get_tm()->tm_mday; }
int Model::getNetworkWeekday()const { int w = sim_get_tm()->tm_wday; return w == 0 ? 7 : w; }
#endif

void Model::setNetworkTime(int h, int m)
{
    networkHour   = h;
    networkMinute = m;
}

void Model::setNetworkDate(int y, int mo, int d, int wd)
{
    networkYear    = y;
    networkMonth   = mo;
    networkDay     = d;
    networkWeekday = wd;
}

// ============================================================
// 日期 / 天气 (拆分组件)
// ============================================================

#ifndef SIMULATOR
int Model::getSimMonth()   const { const ESP_DataStore_t* ds = ESP_GetDataStore(); return (ds && ds->time_valid) ? ds->time.month : 7; }
int Model::getSimDay()     const { const ESP_DataStore_t* ds = ESP_GetDataStore(); return (ds && ds->time_valid) ? ds->time.day   : 2; }
int Model::getSimWeekday() const { const ESP_DataStore_t* ds = ESP_GetDataStore(); return (ds && ds->time_valid) ? ds->time.weekday : 3; }
int Model::getSimTemp()    const { const ESP_DataStore_t* ds = ESP_GetDataStore(); return (ds && ds->weather_valid) ? ds->weather.temperature / 10 : 28; }
void Model::getWeatherDesc(uint16_t* buf, int maxLen) const
{
    const ESP_DataStore_t* ds = ESP_GetDataStore();
    if (!ds || !ds->weather_valid)
    {
        buf[0] = 0x6674; buf[1] = 0; return; /* 晴 */
    }

    /* 英文天气描述 → 中文 Unicode */
    static const uint16_t QING[]  = {0x6674, 0};                /* 晴 */
    static const uint16_t DUOYUN[]= {0x591A, 0x4E91, 0};       /* 多云 */
    static const uint16_t YIN[]   = {0x9634, 0};                /* 阴 */
    static const uint16_t YU[]    = {0x96E8, 0};                /* 雨 */
    static const uint16_t XIAOYU[]= {0x5C0F, 0x96E8, 0};       /* 小雨 */
    static const uint16_t DAYU[]  = {0x5927, 0x96E8, 0};       /* 大雨 */
    static const uint16_t XUE[]   = {0x96EA, 0};                /* 雪 */
    static const uint16_t WU[]    = {0x96FE, 0};                /* 雾 */
    static const uint16_t LEIYU[] = {0x96F7, 0x96E8, 0};       /* 雷雨 */

    const uint16_t* desc = QING; /* 默认晴 */
    const char* s = ds->weather.description;

    if (strstr(s, "Thunderstorm"))     desc = LEIYU;
    else if (strstr(s, "Heavy rain"))  desc = DAYU;
    else if (strstr(s, "Light rain"))  desc = XIAOYU;
    else if (strstr(s, "Rain"))        desc = YU;
    else if (strstr(s, "Snow"))        desc = XUE;
    else if (strstr(s, "Fog") || strstr(s, "Mist")) desc = WU;
    else if (strstr(s, "Overcast"))    desc = YIN;
    else if (strstr(s, "Partly cloudy")) desc = DUOYUN;
    else if (strstr(s, "Cloudy"))      desc = DUOYUN;
    else if (strstr(s, "Sunny") || strstr(s, "Clear")) desc = QING;

    int i = 0;
    while (desc[i] && i < maxLen - 1) { buf[i] = desc[i]; i++; }
    buf[i] = 0;
}

float Model::getSimTempValue() const { return aht20_temperature > 0.1f ? aht20_temperature : 27.8f; }
int Model::getSimGas()       const { return (int)g_mq4_ppm; }
int Model::getSimHumidity()  const { return (int)aht20_humidity > 0 ? (int)aht20_humidity : 89; }
int Model::getSimStatus()    const { return 0; }
int Model::getBatteryPercentage() const { return (int)g_battery_percentage; }
float Model::getBatteryVoltage()   const { return g_battery_voltage; }
#else
/* 模拟器：使用 PC 系统时间 */
int Model::getSimMonth()   const { return sim_get_tm()->tm_mon + 1; }
int Model::getSimDay()     const { return sim_get_tm()->tm_mday; }
int Model::getSimWeekday() const { int w = sim_get_tm()->tm_wday; return w == 0 ? 7 : w; }
int Model::getSimTemp()    const { return 28; }
void Model::getWeatherDesc(uint16_t* buf, int maxLen) const
{
    /* 默认显示"晴"(0x6674) */
    static const uint16_t desc[] = {0x6674, 0x0000};
    int i = 0;
    while (desc[i] && i < maxLen - 1) { buf[i] = desc[i]; i++; }
    buf[i] = 0;
}

float Model::getSimTempValue() const {
    static const float v[] = {27.8f, 26.3f, 24.8f};
    return v[(simTick / 60) % 3];
}
int Model::getSimGas() const {
    static const int v[] = {169, 210, 185};
    return v[(simTick / 60) % 3];
}
int Model::getSimHumidity() const {
    static const int v[] = {89, 65, 82};
    return v[(simTick / 60) % 3];
}
int Model::getSimStatus() const {
    static const int v[] = {0, 1, 2};
    return v[(simTick / 60) % 3];
}
int Model::getBatteryPercentage() const {
    static const int v[] = {85, 72, 95, 48, 22, 60};
    return v[(simTick / 120) % 6];
}
float Model::getBatteryVoltage() const { return 3.0f; }
#endif
