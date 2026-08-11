/**
 * dashboard.js - 传感器仪表盘
 */
const api = require('../../utils/api')
const { DEVICE } = require('../../utils/constants')
const app = getApp()

Page({
  data: {
    connected: false,
    sensorData: null,
    // 预计算的显示值
    disp: {},
    pollInterval: DEVICE.FAST_POLL_INTERVAL,
  },

  onLoad() {
    this.setData({
      connected: app.globalData.connected,
      sensorData: app.globalData.sensorData,
    })
    if (app.globalData.sensorData) this._computeDisplay(app.globalData.sensorData)
    app.onConnectionChange((c) => this.setData({ connected: c }))
    app.onDataUpdate((d) => {
      if (d.sensorData) {
        this.setData({ sensorData: d.sensorData })
        this._computeDisplay(d.sensorData)
      }
    })
    if (app.globalData.connected) this.loadData()
    this._timer = setInterval(() => {
      if (app.globalData.connected) this.loadData()
    }, DEVICE.FAST_POLL_INTERVAL)
  },

  onUnload() { clearInterval(this._timer) },

  async loadData() {
    try {
      const s = await api.getSensors()
      if (s) {
        this.setData({ sensorData: s })
        this._computeDisplay(s)
      }
    } catch (e) { /* silent */ }
  },

  onRefresh() { this.loadData() },

  // 预计算所有显示值，避免 WXML 中使用 .toFixed() 等 JS 方法
  _computeDisplay(s) {
    const d = {}

    // AHT20
    if (s && s.aht20) {
      d.tempStr = s.aht20.temperature.toFixed(1)
      d.humiStr = s.aht20.humidity.toFixed(1)
      d.aht20Valid = s.aht20.valid
    } else {
      d.tempStr = '--'
      d.humiStr = '--'
      d.aht20Valid = false
    }

    // BH1750
    if (s && s.bh1750) {
      d.luxStr = Math.round(s.bh1750.lux).toString()
      d.autoBrightness = s.bh1750.auto_enabled
    } else {
      d.luxStr = '--'
      d.autoBrightness = false
    }

    // AI
    if (s && s.ai) {
      d.aiProbPercent = (s.ai.person_prob * 100).toFixed(1)
      d.aiProbWidth = (s.ai.person_prob * 100).toFixed(0)
      d.aiDetected = s.ai.person_detected
      d.aiColor = s.ai.person_detected ? '#22C55E' : '#64748B'
      d.aiProgressClass = s.ai.person_detected ? 'success' : 'primary'
      d.aiThreshold = s.ai.threshold
    } else {
      d.aiProbPercent = '--'
      d.aiProbWidth = '0'
      d.aiDetected = false
      d.aiColor = '#64748B'
      d.aiProgressClass = 'primary'
      d.aiThreshold = '0.6'
    }

    // LD2410
    if (s && s.ld2410) {
      const ld = s.ld2410
      d.ldMovingDist = ld.moving_distance != null ? String(ld.moving_distance) : '--'
      d.ldMovingEnergy = ld.moving_energy != null ? String(ld.moving_energy) : '--'
      d.ldStationaryDist = ld.stationary_distance != null ? String(ld.stationary_distance) : '--'
      d.ldStationaryEnergy = ld.stationary_energy != null ? String(ld.stationary_energy) : '--'
      d.ldPersonPresent = ld.person_present
      d.ldStatusDotClass = ld.person_present ? 'online' : ''
      d.ldMotionState = ld.motion_state ? '有运动' : '无运动'
      d.ldFrameCount = ld.frame_count != null ? String(ld.frame_count) : '--'
    } else {
      d.ldMovingDist = '--'; d.ldMovingEnergy = '--'
      d.ldStationaryDist = '--'; d.ldStationaryEnergy = '--'
      d.ldPersonPresent = false; d.ldStatusDotClass = ''
      d.ldMotionState = '无运动'; d.ldFrameCount = '--'
    }

    // MQ-4
    if (s && s.mq4) {
      d.mq4VoltageStr = s.mq4.voltage.toFixed(3)
      d.mq4VoltageColor = s.mq4.voltage > 1.0 ? '#EF4444' : '#22C55E'
      d.mq4AdcStr = s.mq4.adc_raw != null ? String(s.mq4.adc_raw) : '--'
    }

    // System
    if (s && s.system) {
      d.sysUptime = this._formatUptime(s.system.uptime)
      d.sysLowPower = s.system.low_power
    }

    this.setData({ disp: d })
  },

  _formatUptime(sec) {
    if (!sec && sec !== 0) return '--'
    const h = Math.floor(sec / 3600)
    const m = Math.floor((sec % 3600) / 60)
    const s = sec % 60
    return h + '时' + m + '分' + s + '秒'
  },
})
