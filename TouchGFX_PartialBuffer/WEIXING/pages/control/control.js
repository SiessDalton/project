/**
 * control.js - 设备控制页面
 */
const api = require('../../utils/api')
const { SCREEN_COMMANDS } = require('../../utils/constants')
const app = getApp()

Page({
  data: {
    connected: false,
    lastCmd: '',
    lastResult: '',
    brightness: 100,
  },

  onLoad() {
    this.setData({ connected: app.globalData.connected })
    app.onConnectionChange((c) => this.setData({ connected: c }))
  },

  async sendCmd(e) {
    const cmd = e.currentTarget.dataset.cmd
    if (!cmd) return

    try {
      await api.sendCommand(cmd)
      this.setData({ lastCmd: cmd, lastResult: '✅ 发送成功' })
      wx.showToast({ title: `已发送: ${cmd}`, icon: 'success' })

      // 3秒后清除高亮
      setTimeout(() => { this.setData({ lastCmd: '' }) }, 3000)
    } catch (err) {
      this.setData({ lastResult: '❌ 发送失败' })
      wx.showToast({ title: '命令发送失败', icon: 'none' })
    }
  },

  onBrightnessChange(e) {
    const v = e.detail.value
    this.setData({ brightness: v })
    api.setBrightness(v).catch(() => {})
  },

  onDisconnect() {
    app.disconnectDevice()
    this.setData({ connected: false })
    wx.showToast({ title: '已断开连接', icon: 'none' })
  },
})
