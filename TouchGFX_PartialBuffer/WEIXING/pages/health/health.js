/**
 * health.js - 健康监测页面
 */
const api = require('../../utils/api')
const { DEVICE } = require('../../utils/constants')
const app = getApp()

Page({
  data: {
    connected: false,
    healthData: null,
    disp: {},
  },

  onLoad() {
    this.setData({
      connected: app.globalData.connected,
      healthData: app.globalData.healthData,
    })
    if (app.globalData.healthData) this._computeDisplay(app.globalData.healthData)
    app.onConnectionChange(function(c) { this.setData({ connected: c }) }.bind(this))
    app.onDataUpdate(function(d) {
      if (d.healthData) {
        this.setData({ healthData: d.healthData })
        this._computeDisplay(d.healthData)
      }
    }.bind(this))
    if (app.globalData.connected) this.loadData()
    this._timer = setInterval(function() {
      if (app.globalData.connected) this.loadData()
    }.bind(this), DEVICE.FAST_POLL_INTERVAL)
  },

  onUnload() { clearInterval(this._timer) },

  async loadData() {
    try {
      var h = await api.getHealth()
      if (h) {
        this.setData({ healthData: h })
        this._computeDisplay(h)
      }
    } catch (e) { /* silent */ }
  },

  onRefresh() { this.loadData() },

  _computeDisplay(h) {
    var d = {}
    if (!h) { this.setData({ disp: d }); return }

    // Person probability
    if (h.person_prob != null) {
      d.probPercent = (h.person_prob * 100).toFixed(1)
      d.probWidth = (h.person_prob * 100).toFixed(0)
    } else {
      d.probPercent = '--'
      d.probWidth = '0'
    }
    d.personPresent = !!h.person_present
    d.personColor = d.personPresent ? '#22C55E' : '#64748B'
    d.personStatusText = d.personPresent ? '🟢 检测到人员' : '⚫ 无人'
    d.statusDotClass = d.personPresent ? 'online' : ''
    d.progressClass = d.personPresent ? 'success' : 'warning'

    // Threshold
    d.aiThreshold = (h.ai_threshold != null) ? h.ai_threshold : 0.6

    // Low power
    d.lowPowerActive = !!h.low_power_active
    d.lowPowerText = d.lowPowerActive ? '低功耗模式开启' : '正常运行模式'
    d.lowPowerDesc = d.lowPowerActive ? '仅雷达+AI运行中' : '所有任务运行中'
    d.wakeCount = (h.wake_count != null) ? h.wake_count : 5

    // Posture
    d.postureOn = !!h.posture_on
    d.postureColor = d.postureOn ? '#22C55E' : '#64748B'
    d.postureText = d.postureOn ? 'ON' : 'OFF'
    d.postureCmd = d.postureOn ? 'PTON' : 'PTOF'

    // Fatigue
    d.fatigueOn = !!h.fatigue_on
    d.fatigueColor = d.fatigueOn ? '#F59E0B' : '#64748B'
    d.fatigueText = d.fatigueOn ? 'ON' : 'OFF'
    d.fatigueCmd = d.fatigueOn ? 'FTON' : 'FTOF'

    this.setData({ disp: d })
  },

  async onLowPowerToggle(e) {
    var v = e.detail.value
    try {
      await api.setLowPower(v)
      wx.showToast({ title: v ? '低功耗已开启' : '正常模式', icon: 'success' })
      this.loadData()
    } catch (err) {
      wx.showToast({ title: '设置失败', icon: 'none' })
    }
  },

  async onPostureTap() {
    var isOn = this.data.disp.postureOn
    var cmd = isOn ? 'PTOF' : 'PTON'
    try {
      await api.sendCommand(cmd)
      var h = this.data.healthData || {}
      h.posture_on = isOn ? 0 : 1
      this.setData({ healthData: h })
      this._computeDisplay(h)
      wx.showToast({ title: isOn ? '坐姿监测已关闭' : '坐姿监测已开启', icon: 'success' })
    } catch (err) {
      wx.showToast({ title: '命令发送失败', icon: 'none' })
    }
  },

  async onFatigueTap() {
    var isOn = this.data.disp.fatigueOn
    var cmd = isOn ? 'FTOF' : 'FTON'
    try {
      await api.sendCommand(cmd)
      var h = this.data.healthData || {}
      h.fatigue_on = isOn ? 0 : 1
      this.setData({ healthData: h })
      this._computeDisplay(h)
      wx.showToast({ title: isOn ? '疲劳检测已关闭' : '疲劳检测已开启', icon: 'success' })
    } catch (err) {
      wx.showToast({ title: '命令发送失败', icon: 'none' })
    }
  },
})
