/**
 * app.js - 智能桌面助手 微信小程序
 * 全局状态管理 & 设备连接生命周期
 */

const api = require('./utils/api')
const sync = require('./utils/sync')
const { DEVICE, THEME } = require('./utils/constants')

App({
  onShow() {
    // 每次切回前台立即同步时间
    if (this.globalData.connected) {
      sync.syncTime().catch(() => {})
    }
  },

  onLaunch() {
    // 加载本地存储的配置
    const savedIP = wx.getStorageSync('device_ip') || ''
    if (savedIP) {
      api.setDeviceIP(savedIP)
    }

    const savedSettings = wx.getStorageSync('settings') || {}

    this.globalData.deviceIP = savedIP
    this.globalData.settings = {
      autoConnect: savedSettings.autoConnect !== false, // 默认开启
      pollInterval: savedSettings.pollInterval || DEVICE.POLL_INTERVAL,
      ...savedSettings,
    }

    // 自动连接: 云模式下无需 IP 即可连接
    if (this.globalData.settings.autoConnect) {
      const mode = api.getMode()
      if (mode === api.MODE.CLOUD || savedIP) {
        this.connectDevice()
      }
    }

    // 立即同步天气 (不等连接, 用默认城市)
    const defaultCity = wx.getStorageSync('weather_city') || 'beijing'
    sync.fetchWeather(defaultCity).then(w => {
      wx.setStorageSync('cached_weather', {
        temp: w.temp, humidity: w.humidity,
        desc: w.desc, sunrise: w.sunrise, ts: Date.now()
      })
    }).catch(() => {})
  },

  globalData: {
    // 设备连接
    deviceIP: '',
    connected: false,
    connecting: false,

    // 传感器数据缓存
    sensorData: null,       // 最新传感器数据
    healthData: null,       // 最新健康数据
    deviceConfig: null,     // 设备配置参数
    statusData: null,       // 设备状态（包含天气/时间）

    // 用户设置
    settings: {
      autoConnect: true,
      pollInterval: DEVICE.POLL_INTERVAL,
    },

    // 设备信息
    deviceInfo: {
      model: 'Smart Desktop Assistant',
      version: '1.0.0',
    },

    // 主题
    theme: THEME,
  },

  // ======================== 设备连接 ========================

  /**
   * 连接设备
   * @param {string} ip - 可选，手动指定 IP
   */
  async connectDevice(ip) {
    if (this.globalData.connecting) return

    const mode = api.getMode()

    if (ip) {
      api.setDeviceIP(ip)
      this.globalData.deviceIP = ip
    }

    // 局域网模式需检查 IP, 云模式无需
    if (mode === api.MODE.LOCAL && !api.getDeviceIP()) {
      wx.showToast({ title: '请先设置设备IP', icon: 'none' })
      return false
    }

    this.globalData.connecting = true

    try {
      const result = await api.pingDevice()

      if (result && result.status === 'ok') {
        // 设备在线 (云模式: MQTT 已连接, 局域网: HTTP 可达)
        this.globalData.connected = true
        this.globalData.connecting = false

        if (mode === api.MODE.LOCAL && api.getDeviceIP()) {
          wx.setStorageSync('device_ip', api.getDeviceIP())
        }

        this.refreshAllData()
        this._notifyConnectionChange(true)
        // 启动时间/天气同步 (云模式下替代 ESP32 HTTP 请求)
        this._startSyncTimers()
        return true
      }

      if (result && result.status === 'offline') {
        // 云模式: OneNET API 可达, 但设备 MQTT 未连接
        // 这表示: 云端配置正确, 但 STM32 还没启动或 MQTT 还没连上
        // 仍然标记为 "connected" (因为可以通过云 API 下发命令, 上线后自动送达)
        this.globalData.connected = true
        this.globalData.connecting = false
        console.log('[App] 云模式: API 就绪, 等待设备上线...')
        this.refreshAllData()
        this._notifyConnectionChange(true)
        return true
      }
    } catch (err) {
      console.error('连接设备失败:', err)
    }

    this.globalData.connected = false
    this.globalData.connecting = false
    this._notifyConnectionChange(false)
    return false
  },

  /**
   * 断开设备连接
   */
  disconnectDevice() {
    this.globalData.connected = false
    this.globalData.sensorData = null
    this.globalData.healthData = null
    this.globalData.statusData = null
    this._stopSyncTimers()
    this._notifyConnectionChange(false)
  },

  /**
   * 刷新所有数据
   */
  async refreshAllData() {
    try {
      const [status, sensors, health, config] = await Promise.all([
        api.getStatus().catch(() => null),
        api.getSensors().catch(() => null),
        api.getHealth().catch(() => null),
        api.getConfig().catch(() => null),
      ])

      if (status) this.globalData.statusData = status
      if (sensors) this.globalData.sensorData = sensors
      if (health) this.globalData.healthData = health
      if (config) this.globalData.deviceConfig = config

      this._notifyDataUpdate()
    } catch (err) {
      console.error('刷新数据失败:', err)
      // 数据刷新失败不影响连接状态
    }
  },

  // ======================== 内部通知 ========================

  _connectionCallbacks: [],
  _dataCallbacks: [],

  onConnectionChange(callback) {
    this._connectionCallbacks.push(callback)
  },
  offConnectionChange(callback) {
    this._connectionCallbacks = this._connectionCallbacks.filter(cb => cb !== callback)
  },
  _notifyConnectionChange(connected) {
    this._connectionCallbacks.forEach(cb => cb(connected))
  },

  onDataUpdate(callback) {
    this._dataCallbacks.push(callback)
  },
  offDataUpdate(callback) {
    this._dataCallbacks = this._dataCallbacks.filter(cb => cb !== callback)
  },
  _notifyDataUpdate() {
    this._dataCallbacks.forEach(cb => cb(this.globalData))
  },

  // ======================== 时间/天气同步 ========================

  /**
   * 启动同步定时器: 时间高频 + 天气 30 分钟
   */
  _startSyncTimers() {
    if (this._timeTimer) clearInterval(this._timeTimer)
    if (this._weatherTimer) clearInterval(this._weatherTimer)

    // 立即同步一次
    sync.syncTime().catch(() => {})
    const city = wx.getStorageSync('weather_city') || 'beijing'
    sync.syncAll(city).catch(() => {})

    // 时间: 每 5 秒同步一次 (轻量, 仅发 TIME 指令)
    this._timeTimer = setInterval(() => {
      if (this.globalData.connected) {
        sync.syncTime().catch(() => {})
      }
    }, 5000)

    // 天气: 每 30 分钟同步一次
    this._weatherTimer = setInterval(() => {
      if (this.globalData.connected) {
        const c = wx.getStorageSync('weather_city') || 'beijing'
        sync.syncAll(c).catch(() => {})
      }
    }, 1800000)  // 30 分钟
  },

  /**
   * 停止同步定时器
   */
  _stopSyncTimers() {
    if (this._timeTimer) { clearInterval(this._timeTimer); this._timeTimer = null }
    if (this._weatherTimer) { clearInterval(this._weatherTimer); this._weatherTimer = null }
  },
})
