/**
 * sync.js - 手机端时间/天气/位置 → 推送到 STM32
 *
 * 替代原来的 ESP32 HTTP 请求方式 (SNTP/wttr.in),
 * 利用手机的网络和定位能力, 通过 OneNET MQTT 下发到设备
 */

const onenet = require('./onenet')

// ======================== 天气 API (wttr.in, 免费) ========================

/**
 * 获取天气数据
 * @param {string} city - 城市拼音, 如 "beijing"
 */
function fetchWeather(city) {
  return new Promise((resolve, reject) => {
    wx.request({
      url: `https://wttr.in/${city}?format=j1`,
      timeout: 10000,
      success(res) {
        if (res.statusCode === 200 && res.data) {
          try {
            const c = res.data.current_condition[0]
            const w = res.data.weather[0]
            resolve({
              temp: c.temp_C,              // 当前温度 °C
              humidity: c.humidity,         // 湿度 %
              desc: c.lang_zh?.[0]?.value || c.weatherDesc[0]?.value || '',
              pressure: c.pressure,         // 气压 hPa
              sunrise: w.astronomy[0]?.sunrise || '',  // 日出
              sunset:  w.astronomy[0]?.sunset  || '',  // 日落
            })
          } catch(e) {
            reject(new Error('解析天气数据失败'))
          }
        } else {
          reject(new Error('天气API请求失败'))
        }
      },
      fail: reject
    })
  })
}

// ======================== 主同步函数 ========================

/**
 * 向 STM32 推送全部辅助数据 (时间/天气/位置)
 * 建议定时调用 (每 10 分钟一次)
 *
 * @param {string} city - 城市拼音 (如 "beijing", "shanghai")
 */
async function syncAll(city) {
  city = city || wx.getStorageSync('weather_city') || 'beijing'
  const now = new Date()
  const results = []

  // 1. 时间 (每次同步)
  const timeStr = [
    now.getFullYear(),
    now.getMonth() + 1,
    now.getDate(),
    now.getHours(),
    now.getMinutes(),
    now.getSeconds(),
    now.getDay() || 7  // 0=周日 → 7
  ].join(',')

  try {
    await onenet.sendCommand(`TIME:${timeStr}`)
    // 缓存时间供首页读取
    try {
      wx.setStorageSync('cached_time', {
        year: now.getFullYear(), month: now.getMonth() + 1, day: now.getDate(),
        hour: now.getHours(), minute: now.getMinutes(), second: now.getSeconds(),
        weekday: now.getDay() || 7, ts: Date.now()
      })
    } catch(e) {}
    results.push('time ✅')
  } catch(e) {
    results.push('time ❌')
  }

  // 2. 天气 (每次同步)
  if (city) {
    try {
      const w = await fetchWeather(city)
      const weatherStr = [
        w.temp,
        w.humidity,
        w.desc,
        w.pressure,
        w.sunrise
      ].join(',')
      await onenet.sendCommand(`WEATHER:${weatherStr}`)
      // 缓存天气供首页读取
      try {
        wx.setStorageSync('cached_weather', {
          temp: w.temp, humidity: w.humidity,
          desc: w.desc, sunrise: w.sunrise, ts: Date.now()
        })
      } catch(e) {}
      results.push('weather ✅')
    } catch(e) {
      results.push('weather ❌')
    }
  }

  console.log('[Sync]', results.join(' '))
  return results
}

/**
 * 仅同步时间 (轻量, 可高频调用)
 */
async function syncTime() {
  const now = new Date()
  const timeStr = [
    now.getFullYear(), now.getMonth() + 1, now.getDate(),
    now.getHours(), now.getMinutes(), now.getSeconds(),
    now.getDay() || 7
  ].join(',')
  return onenet.sendCommand(`TIME:${timeStr}`)
}

module.exports = { syncAll, syncTime, fetchWeather }
