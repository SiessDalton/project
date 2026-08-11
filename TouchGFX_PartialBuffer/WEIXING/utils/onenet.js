/**
 * onenet.js - OneNET 云平台 API 封装 (微信小程序端)
 * OneNET Studio 物模型 API
 */

const ONENET_CONFIG = {
  baseURL: 'https://iot-api.heclouds.com',
  productId: 'VdpP846Yj3',
  deviceId: 'STM32H743_ONE',
  // 设备 Token
  token: 'version=2018-10-31&res=products%2FVdpP846Yj3%2Fdevices%2FSTM32H743_ONE&et=1846689361&method=md5&sign=ODST2OiWi%2B8g5zPUFsHH7w%3D%3D',
  timeout: 10000,
}

// ======================== 内部 ========================

function request(path, options = {}) {
  const { method = 'GET', data = null, timeout = ONENET_CONFIG.timeout } = options
  return new Promise((resolve, reject) => {
    wx.request({
      url: `${ONENET_CONFIG.baseURL}${path}`,
      method, data, timeout,
      header: {
        'Content-Type': 'application/json',
        'Authorization': ONENET_CONFIG.token,
      },
      success(res) {
        console.log('[OneNET]', method, path, '→', res.statusCode, JSON.stringify(res.data).substring(0,300))
        if (res.statusCode === 200) {
          const body = res.data
          // 兼容多种 OneNET API 响应格式
          if (body && body.errno === 0) return resolve(body.data || body)
          if (body && body.code === 0)   return resolve(body.data || body)
          if (body && body.success)      return resolve(body.data || body)
          // 直接就是数组/对象 (无包裹)
          if (Array.isArray(body))       return resolve(body)
          if (body && !body.errno && !body.code && !body.error) return resolve(body)
          reject(new Error(body?.error || body?.msg || `errno=${body?.errno}`))
        } else {
          reject(new Error(`HTTP ${res.statusCode}`))
        }
      },
      fail(err) { console.log('[OneNET] FAIL', path, err.errMsg); reject(err) }
    })
  })
}

const DID = ONENET_CONFIG.deviceId
const PID = ONENET_CONFIG.productId

const Q = `product_id=${PID}&device_name=${DID}`

async function getDeviceInfo() {
  return await request(`/thingmodel/query-device-property?${Q}`, { allow404: true })
}

async function getDatastreams() {
  try {
    const r = await request(`/thingmodel/query-device-property?${Q}`)
    if (Array.isArray(r)) return r.map(p => ({id:p.identifier, current_value:String(p.value||''), update_at:p.time||''}))
    return []
  } catch(e) { return [] }
}

async function getDatapoints() { return null }
async function getLatestData() { return getDatastreams() }

function sendCommand(cmd) {
  return request(`/thingmodel/set-device-property?${Q}`, {
    method: 'POST',
    data: {
      product_id: PID,
      device_name: DID,
      params: { cmd: cmd }
    }
  })
}

async function getCommandStatus() { return null }
async function isDeviceOnline() {
  const d = await getDeviceInfo()
  return !!(d && d.online)
}

// ======================== 数据转换 ========================

function convertToAppFormat(datastreams) {
  const r = {}
  if (!datastreams || !Array.isArray(datastreams)) return r
  datastreams.forEach(ds => {
    if (ds.id && ds.current_value !== undefined && ds.current_value !== null) {
      const n = parseFloat(ds.current_value)
      r[ds.id] = isNaN(n) ? ds.current_value : n
    }
  })
  return r
}

function buildSensorResponse(ds) {
  const r = convertToAppFormat(ds)
  return {
    aht20:  { temperature: r.temperature || 0, humidity: r.humidity || 0, valid: (r.temperature != null) ? 1 : 0 },
    bh1750: { lux: r.lux || 0, valid: (r.lux != null) ? 1 : 0, auto_enabled: r.auto_brightness || 0 },
    ld2410: { person_present: r.person_present || 0, moving_distance: r.moving_distance || 0, moving_energy: r.moving_energy || 0, stationary_distance: r.stationary_distance || 0, stationary_energy: r.stationary_energy || 0, motion_state: r.motion_state || 0, frame_count: 0 },
    ai:     { person_prob: r.ai_person_prob || 0, threshold: 0.6, person_detected: r.ai_person_detected || 0 },
    mq4:    { adc_raw: r.gas_adc || 0, voltage: r.gas_voltage || 0 },
    system: { uptime: r.uptime || 0, low_power: r.low_power || 0 }
  }
}

function buildStatusResponse(ds) {
  const r = convertToAppFormat(ds)

  // 读取 sync.js 推送的天气/时间缓存
  let timeData = null
  let weatherData = null
  try {
    const cached = wx.getStorageSync('cached_weather')
    if (cached && Date.now() - cached.ts < 3600000) {  // 1小时内有效
      weatherData = cached
    }
  } catch(e) {}
  try {
    const cachedTime = wx.getStorageSync('cached_time')
    if (cachedTime && Date.now() - cachedTime.ts < 30000) {  // 30秒内有效
      timeData = cachedTime
    }
  } catch(e) {}

  return {
    temperature: (r.temperature != null) ? r.temperature : 0,
    humidity: (r.humidity != null) ? r.humidity : 0,
    person_present: r.person_present || 0,
    person_prob: r.ai_person_prob || 0,
    time: timeData,
    weather: weatherData,
    device: { ip: '', ssid: '', rssi: 0, uptime: r.uptime || 0, low_power: r.low_power || 0 }
  }
}

async function pingDevice() {
  try {
    const info = await getDeviceInfo()
    return info
      ? { status: 'ok', uptime: 0, version: 'cloud', online: true }
      : { status: 'offline', uptime: 0, version: 'cloud', online: false }
  } catch (e) {
    throw new Error('OneNET 连接失败: ' + (e.message || ''))
  }
}

// ======================== 配置管理 ========================

function setConfig(c) {
  if (c.apiKey !== undefined) ONENET_CONFIG.apiKey = c.apiKey
  if (c.deviceId !== undefined) ONENET_CONFIG.deviceId = c.deviceId
  if (c.productId !== undefined) ONENET_CONFIG.productId = c.productId
}

module.exports = {
  getDeviceInfo, getDatastreams, getDatapoints, getLatestData,
  sendCommand, getCommandStatus, isDeviceOnline, pingDevice,
  convertToAppFormat, buildSensorResponse, buildStatusResponse,
  setConfig, ONENET_CONFIG,
}
