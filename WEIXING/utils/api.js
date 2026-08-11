/**
 * api.js - 智能桌面助手 API 封装 (双模式)
 *
 * 支持两种连接模式:
 *   1. local  — 局域网直连 (设备 HTTP Server, 端口 80)
 *   2. cloud  — OneNET 云平台 (MQTT + REST API)
 *
 * 切换方式: setMode('local') 或 setMode('cloud')
 */

const { DEVICE } = require('./constants')
const onenet = require('./onenet')

// ======================== 连接模式 ========================

const MODE = {
  LOCAL: 'local',   // 局域网直连
  CLOUD: 'cloud',   // OneNET 云平台
}

let currentMode = MODE.CLOUD   // 默认云模式 (OneNET 已配置)

function setMode(mode) {
  if (mode === MODE.LOCAL || mode === MODE.CLOUD) {
    currentMode = mode
    try { wx.setStorageSync('api_mode', mode) } catch (e) { /* silent */ }
  }
}

function getMode() {
  return currentMode
}

// 启动时恢复模式设置
try {
  const savedMode = wx.getStorageSync('api_mode')
  if (savedMode === MODE.LOCAL) currentMode = MODE.LOCAL
} catch (e) { /* silent */ }

// ======================== 局域网配置 ========================

const DEFAULT_CONFIG = {
  baseURL: '',               // 设备 IP 地址，运行时设置
  timeout: 5000,             // 请求超时 (ms)
  retryCount: 2,             // 重试次数
}

let config = { ...DEFAULT_CONFIG }

/**
 * 设置设备 IP 地址 (仅局域网模式)
 */
function setDeviceIP(ip) {
  config.baseURL = `http://${ip}`
}

/**
 * 获取当前设备 IP (仅局域网模式)
 */
function getDeviceIP() {
  return config.baseURL.replace('http://', '')
}

// ======================== 局域网 HTTP 请求 ========================

function localRequest(path, options = {}) {
  const {
    method = 'GET',
    data = null,
    timeout = config.timeout,
    retries = config.retryCount,
  } = options

  if (!config.baseURL) {
    return Promise.reject(new Error('未配置设备 IP 地址'))
  }

  const url = `${config.baseURL}${path}`

  return new Promise((resolve, reject) => {
    const attempt = (remainingRetries) => {
      wx.request({
        url,
        method,
        data,
        header: { 'Content-Type': 'application/json' },
        timeout,
        success(res) {
          if (res.statusCode === 200) {
            resolve(res.data)
          } else {
            const err = new Error(`HTTP ${res.statusCode}`)
            err.statusCode = res.statusCode
            err.data = res.data
            reject(err)
          }
        },
        fail(err) {
          if (remainingRetries > 0) {
            setTimeout(() => attempt(remainingRetries - 1), 500)
          } else {
            reject(err)
          }
        }
      })
    }
    attempt(retries)
  })
}

// ======================== 统一 API 接口 ========================

/**
 * 检查设备连接 (云模式: OneNET 设备在线状态, 局域网模式: /api/ping)
 *
 * 返回: { status: 'ok'|'offline', ... }
 * 云模式下 status='offline' 表示 OneNET API 可达但设备 MQTT 未连接 (STM32 端未启动)
 */
function pingDevice() {
  if (currentMode === MODE.CLOUD) {
    return onenet.pingDevice()
  }
  return localRequest('/api/ping', { timeout: DEVICE.PING_TIMEOUT })
}

/**
 * 获取设备状态总览
 */
async function getStatus() {
  if (currentMode === MODE.CLOUD) {
    try {
      const datastreams = await onenet.getDatastreams()
      return onenet.buildStatusResponse(datastreams)
    } catch (e) {
      console.error('[API] Cloud getStatus failed:', e)
      throw e
    }
  }
  return localRequest('/api/status')
}

/**
 * 获取传感器详细数据
 */
async function getSensors() {
  if (currentMode === MODE.CLOUD) {
    try {
      const datastreams = await onenet.getDatastreams()
      return onenet.buildSensorResponse(datastreams)
    } catch (e) {
      console.error('[API] Cloud getSensors failed:', e)
      throw e
    }
  }
  return localRequest('/api/sensors')
}

/**
 * 获取健康监测数据 (云模式下数据来自传感器)
 */
async function getHealth() {
  if (currentMode === MODE.CLOUD) {
    try {
      const datastreams = await onenet.getDatastreams()
      const raw = onenet.convertToAppFormat(datastreams)
      return {
        person_present: raw.person_present || 0,
        person_prob: raw.ai_person_prob || 0,
        posture_on: 0,
        posture_warning: 0,
        fatigue_on: 0,
        fatigue_warning: 0,
        low_power_active: raw.low_power || 0,
        ai_threshold: 0.6,
        wake_count: 5,
      }
    } catch (e) {
      console.error('[API] Cloud getHealth failed:', e)
      throw e
    }
  }
  return localRequest('/api/health')
}

/**
 * 获取设备配置参数 (云模式下从常量文件获取)
 */
async function getConfig() {
  if (currentMode === MODE.CLOUD) {
    const { DISPLAY, MCU, QSPI_FLASH, AI, FREERTOS, SENSORS, WIFI, GPIO, FIRMWARE } = require('./constants')
    return {
      display: DISPLAY,
      mcu: MCU,
      qspi_flash: QSPI_FLASH,
      ai: AI,
      freertos: FREERTOS,
      sensors: SENSORS,
      wifi: WIFI,
      gpio: GPIO,
      firmware: FIRMWARE,
    }
  }
  return localRequest('/api/config')
}

/**
 * 发送控制命令 (云模式通过 OneNET MQTT 下发, 局域网通过 HTTP POST)
 */
function sendCommand(cmd) {
  if (currentMode === MODE.CLOUD) {
    return onenet.sendCommand(cmd)
  }
  return localRequest('/api/control', {
    method: 'POST',
    data: { cmd },
  })
}

/**
 * 设置设备参数
 */
function setParameter(key, value) {
  if (currentMode === MODE.CLOUD) {
    // 云模式下通过自定义命令下发参数
    return onenet.sendCommand(`SET:${key}:${value}`)
  }
  return localRequest('/api/settings', {
    method: 'POST',
    data: { key, value: String(value) },
  })
}

/**
 * 设置背光亮度
 */
function setBrightness(percent) {
  return setParameter('brightness', String(Math.max(0, Math.min(100, percent))))
}

/**
 * 开关自动亮度
 */
function setAutoBrightness(enabled) {
  return setParameter('auto_brightness', enabled ? '1' : '0')
}

/**
 * 开关低功耗模式
 */
function setLowPower(enabled) {
  return setParameter('low_power', enabled ? '1' : '0')
}

// ======================== 局域网设备扫描 ========================

/**
 * 扫描局域网设备 (仅局域网模式)
 */
async function scanDevice(subnet = '192.168.1', start = 1, end = 50) {
  if (currentMode === MODE.CLOUD) {
    // 云模式: 直接检查 OneNET 设备在线状态
    const online = await onenet.isDeviceOnline()
    return online ? 'cloud' : null
  }

  // 局域网扫描 (保留原有逻辑)
  const originalBaseURL = config.baseURL
  const promises = []
  const MAX_CONCURRENT = 10
  let foundIP = null

  for (let batch = start; batch <= end; batch += MAX_CONCURRENT) {
    const batchEnd = Math.min(batch + MAX_CONCURRENT - 1, end)
    const batchPromises = []

    for (let i = batch; i <= batchEnd; i++) {
      const ip = `${subnet}.${i}`
      config.baseURL = `http://${ip}`
      batchPromises.push(
        localRequest('/api/ping', { timeout: 1500, retries: 0 })
          .then(() => { foundIP = ip })
          .catch(() => null)
      )
    }

    await Promise.race([
      Promise.all(batchPromises),
      new Promise(resolve => setTimeout(resolve, 3000))
    ])

    if (foundIP) break
  }

  config.baseURL = originalBaseURL
  return foundIP || null
}

// ======================== 导出 ========================

module.exports = {
  // 模式管理
  MODE,
  setMode,
  getMode,

  // 局域网配置
  setDeviceIP,
  getDeviceIP,

  // 核心 API (自动适配模式)
  pingDevice,
  getStatus,
  getSensors,
  getHealth,
  getConfig,
  sendCommand,
  setParameter,
  setBrightness,
  setAutoBrightness,
  setLowPower,

  // 工具
  scanDevice,
}
