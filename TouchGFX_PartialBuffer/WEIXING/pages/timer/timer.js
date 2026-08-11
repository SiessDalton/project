/**
 * timer.js - 专注计时器页面
 */
const api = require('../../utils/api')
const app = getApp()

function padZero(n) {
  if (n == null) return '00'
  return n < 10 ? '0' + n : '' + n
}

Page({
  data: {
    connected: false,
    running: false,
    paused: false,
    presetMinutes: 25,
    minutes: 25,
    seconds: 0,
    totalSeconds: 25 * 60,
    remainingSeconds: 25 * 60,
    totalSessions: 0,
    totalMinutes: 0,
    todaySessions: 0,
    // Display strings
    minStr: '25',
    secStr: '00',
    timerColor: '#6366F1',
    preset15class: '', preset25class: 'active', preset30class: '',
    preset45class: '', preset60class: '',
  },

  onLoad() {
    this.setData({ connected: app.globalData.connected })
    app.onConnectionChange(function(c) { this.setData({ connected: c }) }.bind(this))

    var sessions = wx.getStorageSync('focus_sessions') || []
    var today = new Date().toDateString()
    this.setData({
      totalSessions: sessions.length,
      totalMinutes: sessions.reduce(function(s, x) { return s + x.minutes }, 0),
      todaySessions: sessions.filter(function(s) { return s.date === today }).length,
    })
  },

  onUnload() { this._stopTimer() },

  _updatePresetClass(min) {
    this.setData({
      preset15class: min === 15 ? 'active' : '',
      preset25class: min === 25 ? 'active' : '',
      preset30class: min === 30 ? 'active' : '',
      preset45class: min === 45 ? 'active' : '',
      preset60class: min === 60 ? 'active' : '',
    })
  },

  _updateDisplay(min, sec, running) {
    this.setData({
      minStr: padZero(min),
      secStr: padZero(sec),
      timerColor: running ? '#6366F1' : 'var(--text-primary)',
    })
  },

  setPreset(e) {
    var min = parseInt(e.currentTarget.dataset.min)
    this._stopTimer()
    this.setData({
      presetMinutes: min, minutes: min, seconds: 0,
      totalSeconds: min * 60, remainingSeconds: min * 60,
      running: false, paused: false,
    })
    this._updatePresetClass(min)
    this._updateDisplay(min, 0, false)
  },

  adjMin(e) {
    var d = parseInt(e.currentTarget.dataset.d)
    var m = this.data.presetMinutes + d
    if (m < 1) m = 1
    if (m > 180) m = 180
    this._stopTimer()
    this.setData({
      presetMinutes: m, minutes: m, seconds: 0,
      totalSeconds: m * 60, remainingSeconds: m * 60,
      running: false, paused: false,
    })
    this._updatePresetClass(m)
    this._updateDisplay(m, 0, false)
  },

  startTimer() {
    api.sendCommand('TIMER').catch(function() {})
    this.setData({ running: true, paused: false })
    this._updateDisplay(this.data.minutes, this.data.seconds, true)
    var self = this
    this._interval = setInterval(function() {
      if (self.data.paused) return
      var r = self.data.remainingSeconds - 1
      if (r <= 0) { self._completeSession(); return }
      var m = Math.floor(r / 60), s = r % 60
      self.setData({ remainingSeconds: r, minutes: m, seconds: s })
      self._updateDisplay(m, s, true)
    }, 1000)
  },

  pauseTimer() { this.setData({ paused: true }) },

  resumeTimer() {
    this.setData({ paused: false })
    this._updateDisplay(this.data.minutes, this.data.seconds, true)
  },

  stopTimer() { this._stopTimer() },

  _stopTimer() {
    if (this._interval) clearInterval(this._interval)
    var m = this.data.presetMinutes
    this.setData({
      running: false, paused: false,
      minutes: m, seconds: 0, remainingSeconds: m * 60,
    })
    this._updateDisplay(m, 0, false)
  },

  _completeSession() {
    if (this._interval) clearInterval(this._interval)
    var sessions = wx.getStorageSync('focus_sessions') || []
    var today = new Date().toDateString()
    sessions.push({ date: today, minutes: this.data.presetMinutes, completedAt: Date.now() })
    wx.setStorageSync('focus_sessions', sessions)

    this.setData({
      running: false, paused: false,
      minutes: 0, seconds: 0, remainingSeconds: 0,
      totalSessions: sessions.length,
      totalMinutes: sessions.reduce(function(s, x) { return s + x.minutes }, 0),
      todaySessions: sessions.filter(function(s) { return s.date === today }).length,
    })
    this._updateDisplay(0, 0, false)

    wx.showToast({ title: '专注完成! 🎉', icon: 'success' })
    wx.vibrateShort()

    var self = this
    setTimeout(function() {
      var m = self.data.presetMinutes
      self.setData({ minutes: m, seconds: 0, remainingSeconds: m * 60 })
      self._updateDisplay(m, 0, false)
    }, 2000)
  },
})
