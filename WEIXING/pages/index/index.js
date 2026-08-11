/**
 * index.js - 首页：设备连接与状态总览
 */
const api = require('../../utils/api')
const { DEVICE } = require('../../utils/constants')
const app = getApp()

function getTimeGreeting() {
  const h = new Date().getHours()
  if (h < 6) return '夜深了 🌙'
  if (h < 9) return '早上好 ☀️'
  if (h < 12) return '上午好 🌤️'
  if (h < 14) return '中午好 ☀️'
  if (h < 18) return '下午好 🌈'
  if (h < 22) return '晚上好 🌙'
  return '夜深了 🌙'
}

Page({
  data: {
    connected: false,
    connecting: false,
    deviceIP: '',
    statusData: null,
    disp: { greeting: getTimeGreeting() },
  },

  onLoad() {
    this.setData({
      connected: app.globalData.connected,
      deviceIP: app.globalData.deviceIP,
      statusData: app.globalData.statusData,
    })
    if (app.globalData.statusData) this._computeDisplay(app.globalData.statusData)

    app.onConnectionChange(function(connected) {
      this.setData({ connected: connected, disp: { greeting: getTimeGreeting() } })
      if (connected) this.loadData()
    }.bind(this))

    app.onDataUpdate(function(data) {
      if (data.statusData) {
        this.setData({ statusData: data.statusData })
        this._computeDisplay(data.statusData)
      }
    }.bind(this))

    if (app.globalData.connected) this.loadData()

    this._timer = setInterval(function() {
      if (app.globalData.connected) this.loadData()
    }.bind(this), DEVICE.POLL_INTERVAL)
  },

  onUnload() { clearInterval(this._timer) },

  async loadData() {
    try {
      const status = await api.getStatus()
      if (status) {
        this.setData({ statusData: status })
        this._computeDisplay(status)
      }
    } catch (e) {
      // API 失败时显示默认值
      const defaultStatus = {
        temperature: 0, humidity: 0,
        person_present: 0, person_prob: 0,
        time: null, weather: null,
        device: { ip: '', ssid: '', rssi: 0, uptime: 0, low_power: 0 }
      }
      this.setData({ statusData: defaultStatus })
      this._computeDisplay(defaultStatus)
    }
  },

  _computeDisplay(s) {
    var d = { greeting: getTimeGreeting() }
    if (!s) { this.setData({ disp: d }); return }

    // Temperature
    d.tempStr = (s.temperature != null) ? s.temperature.toFixed(1) : '--'
    // Humidity
    d.humiStr = (s.humidity != null) ? s.humidity.toFixed(1) : '--'

    // Person
    d.personPresent = !!s.person_present
    d.personColor = d.personPresent ? '#22C55E' : '#64748B'
    d.personText = d.personPresent ? '有人' : '无人'

    // AI probability
    if (s.person_prob != null) {
      d.aiProbStr = (s.person_prob * 100).toFixed(0)
    } else {
      d.aiProbStr = '--'
    }

    // Weather
    if (s.weather) {
      d.weatherTemp = s.weather.temp
      d.weatherDesc = s.weather.desc
      d.weatherHumidity = s.weather.humidity
      d.weatherSunrise = s.weather.sunrise || ''
    } else {
      d.weatherTemp = '--'
      d.weatherDesc = ''
      d.weatherHumidity = '--'
      d.weatherSunrise = ''
    }

    // Time
    if (s.time) {
      var min = s.time.minute
      d.timeStr = s.time.hour + ':' + (min < 10 ? '0' + min : min)
      d.dateStr = s.time.year + '/' + s.time.month + '/' + s.time.day
    } else {
      d.timeStr = '--:--'
      d.dateStr = ''
    }

    // 位置信息 (从缓存读取省份-城市)
    try {
      const city = wx.getStorageSync('weather_city') || 'beijing'
      // 从 PROVINCES 找省份名
      const provinces = [
        { name: '北京', cities: ['beijing'] }, { name: '上海', cities: ['shanghai'] },
        { name: '天津', cities: ['tianjin'] }, { name: '重庆', cities: ['chongqing'] },
        { name: '广东', cities: ['guangzhou','shenzhen','dongguan','foshan','zhuhai','huizhou','zhongshan','shantou','zhanjiang','jiangmen','zhaoqing','maoming','shaoguan','meizhou'] },
        { name: '浙江', cities: ['hangzhou','ningbo','wenzhou','jiaxing','huzhou','shaoxing','jinhua','taizhou','zhoushan','lishui'] },
        { name: '江苏', cities: ['nanjing','suzhou','wuxi','changzhou','nantong','xuzhou','yangzhou','zhenjiang','yancheng','taizhou','huaian','lianyungang'] },
        { name: '山东', cities: ['jinan','qingdao','yantai','weifang','weihai','linyi','zibo','jining','taian','rizhao','heze','dezhou','liaocheng','binzhou'] },
        { name: '福建', cities: ['fuzhou','xiamen','quanzhou','zhangzhou','putian','longyan','ningde','sanming'] },
        { name: '四川', cities: ['chengdu','mianyang','deyang','yibin','nanchong','luzhou','leshan','dazhou'] },
        { name: '湖北', cities: ['wuhan','yichang','xiangyang','jingzhou','huangshi','shiyan','ezhou','xiaogan'] },
        { name: '湖南', cities: ['changsha','zhuzhou','xiangtan','hengyang','yueyang','changde','zhangjiajie','chenzhou'] },
        { name: '河南', cities: ['zhengzhou','luoyang','kaifeng','nanyang','xinxiang','xinyang','anyang','xuchang'] },
        { name: '河北', cities: ['shijiazhuang','tangshan','baoding','handan','qinhuangdao','langfang','cangzhou','zhangjiakou'] },
        { name: '辽宁', cities: ['shenyang','dalian','anshan','jinzhou','dandong','yingkou','panjin','huludao'] },
        { name: '吉林', cities: ['changchun','jilin','yanji','siping'] },
        { name: '黑龙江', cities: ['haerbin','qiqihaer','daqing','mudanjiang'] },
        { name: '陕西', cities: ['xian','xianyang','baoji','hanzhong','yanan','yulin'] },
        { name: '山西', cities: ['taiyuan','datong','linfen','yuncheng','jinzhong','changzhi'] },
        { name: '安徽', cities: ['hefei','wuhu','bengbu','anqing','huangshan','maanshan'] },
        { name: '江西', cities: ['nanchang','jiujiang','ganzhou','jingdezhen','shangrao','yichun'] },
        { name: '云南', cities: ['kunming','dali','lijiang','xishuangbanna','yuxi','qujing'] },
        { name: '贵州', cities: ['guiyang','zunyi','anshun','bijie'] },
        { name: '广西', cities: ['nanning','guilin','liuzhou','beihai','wuzhou'] },
        { name: '海南', cities: ['haikou','sanya'] },
        { name: '甘肃', cities: ['lanzhou','dunhuang','tianshui','jiuquan'] },
        { name: '青海', cities: ['xining','geermu'] },
        { name: '宁夏', cities: ['yinchuan','shizuishan'] },
        { name: '新疆', cities: ['wulumuqi','kashi','yili','kelamayi'] },
        { name: '西藏', cities: ['lasa','rikaze'] },
        { name: '内蒙古', cities: ['huhehaote','baotou','eerduosi','chifeng'] },
        { name: '香港', cities: ['hongkong'] },
        { name: '澳门', cities: ['macau'] },
        { name: '台湾', cities: ['taipei','gaoxiong','taichung'] },
      ]
      const cityNames = {
        'beijing':'北京','shanghai':'上海','tianjin':'天津','chongqing':'重庆',
        'guangzhou':'广州','shenzhen':'深圳','dongguan':'东莞','foshan':'佛山',
        'zhuhai':'珠海','huizhou':'惠州','zhongshan':'中山','shantou':'汕头',
        'zhanjiang':'湛江','jiangmen':'江门','zhaoqing':'肇庆','maoming':'茂名',
        'shaoguan':'韶关','meizhou':'梅州','hangzhou':'杭州','ningbo':'宁波',
        'wenzhou':'温州','jiaxing':'嘉兴','huzhou':'湖州','shaoxing':'绍兴',
        'jinhua':'金华','taizhou':'台州','zhoushan':'舟山','lishui':'丽水',
        'nanjing':'南京','suzhou':'苏州','wuxi':'无锡','changzhou':'常州',
        'nantong':'南通','xuzhou':'徐州','yangzhou':'扬州','zhenjiang':'镇江',
        'yancheng':'盐城','huaian':'淮安','lianyungang':'连云港',
        'jinan':'济南','qingdao':'青岛','yantai':'烟台','weifang':'潍坊',
        'weihai':'威海','linyi':'临沂','zibo':'淄博','jining':'济宁',
        'taian':'泰安','rizhao':'日照','heze':'菏泽','dezhou':'德州',
        'liaocheng':'聊城','binzhou':'滨州','fuzhou':'福州','xiamen':'厦门',
        'quanzhou':'泉州','zhangzhou':'漳州','putian':'莆田','longyan':'龙岩',
        'ningde':'宁德','sanming':'三明','chengdu':'成都','mianyang':'绵阳',
        'deyang':'德阳','yibin':'宜宾','nanchong':'南充','luzhou':'泸州',
        'leshan':'乐山','dazhou':'达州','wuhan':'武汉','yichang':'宜昌',
        'xiangyang':'襄阳','jingzhou':'荆州','huangshi':'黄石','shiyan':'十堰',
        'ezhou':'鄂州','xiaogan':'孝感','changsha':'长沙','zhuzhou':'株洲',
        'xiangtan':'湘潭','hengyang':'衡阳','yueyang':'岳阳','changde':'常德',
        'zhangjiajie':'张家界','chenzhou':'郴州','zhengzhou':'郑州','luoyang':'洛阳',
        'kaifeng':'开封','nanyang':'南阳','xinxiang':'新乡','xinyang':'信阳',
        'anyang':'安阳','xuchang':'许昌','shijiazhuang':'石家庄','tangshan':'唐山',
        'baoding':'保定','handan':'邯郸','qinhuangdao':'秦皇岛','langfang':'廊坊',
        'cangzhou':'沧州','zhangjiakou':'张家口','shenyang':'沈阳','dalian':'大连',
        'anshan':'鞍山','jinzhou':'锦州','dandong':'丹东','yingkou':'营口',
        'panjin':'盘锦','huludao':'葫芦岛','changchun':'长春','jilin':'吉林',
        'yanji':'延吉','siping':'四平','haerbin':'哈尔滨','qiqihaer':'齐齐哈尔',
        'daqing':'大庆','mudanjiang':'牡丹江','xian':'西安','xianyang':'咸阳',
        'baoji':'宝鸡','hanzhong':'汉中','yanan':'延安','yulin':'榆林',
        'taiyuan':'太原','datong':'大同','linfen':'临汾','yuncheng':'运城',
        'jinzhong':'晋中','changzhi':'长治','hefei':'合肥','wuhu':'芜湖',
        'bengbu':'蚌埠','anqing':'安庆','huangshan':'黄山','maanshan':'马鞍山',
        'nanchang':'南昌','jiujiang':'九江','ganzhou':'赣州','jingdezhen':'景德镇',
        'shangrao':'上饶','yichun':'宜春','kunming':'昆明','dali':'大理',
        'lijiang':'丽江','xishuangbanna':'西双版纳','yuxi':'玉溪','qujing':'曲靖',
        'guiyang':'贵阳','zunyi':'遵义','anshun':'安顺','bijie':'毕节',
        'nanning':'南宁','guilin':'桂林','liuzhou':'柳州','beihai':'北海',
        'wuzhou':'梧州','haikou':'海口','sanya':'三亚','lanzhou':'兰州',
        'dunhuang':'敦煌','tianshui':'天水','jiuquan':'酒泉','xining':'西宁',
        'geermu':'格尔木','yinchuan':'银川','shizuishan':'石嘴山',
        'wulumuqi':'乌鲁木齐','kashi':'喀什','yili':'伊犁','kelamayi':'克拉玛依',
        'lasa':'拉萨','rikaze':'日喀则','huhehaote':'呼和浩特','baotou':'包头',
        'eerduosi':'鄂尔多斯','chifeng':'赤峰','hongkong':'香港','macau':'澳门',
        'taipei':'台北','gaoxiong':'高雄','taichung':'台中',
      }
      let provName = ''
      for (const p of provinces) {
        if (p.cities.includes(city)) { provName = p.name; break }
      }
      const cityName = cityNames[city] || city
      d.locationStr = provName ? provName + '-' + cityName : cityName
    } catch(e) {
      d.locationStr = '北京-北京'
    }

    // Online status
    d.onlineBadgeClass = 'online'
    d.onlineBadgeText = 'ONLINE'

    this.setData({ disp: d })
  },

  onIPInput(e) { this.setData({ deviceIP: e.detail.value }) },

  async onConnectTap() {
    if (this.data.connecting) return
    var ip = this.data.deviceIP.trim()
    if (!ip) { wx.showToast({ title: '请输入设备IP', icon: 'none' }); return }
    this.setData({ connecting: true })
    var ok = await app.connectDevice(ip)
    this.setData({ connecting: false, connected: ok })
    wx.showToast({ title: ok ? '连接成功!' : '连接失败', icon: ok ? 'success' : 'none' })
    if (ok) this.loadData()
  },

  async onScanTap() {
    wx.showLoading({ title: '扫描中...' })
    try {
      var ip = await api.scanDevice()
      wx.hideLoading()
      if (ip) { this.setData({ deviceIP: ip }); wx.showToast({ title: '发现设备: ' + ip, icon: 'success' }) }
      else wx.showToast({ title: '未发现设备', icon: 'none' })
    } catch (e) { wx.hideLoading(); wx.showToast({ title: '扫描失败', icon: 'none' }) }
  },

  onRefresh() { this.loadData() },

  goDashboard() { wx.switchTab({ url: '/pages/dashboard/dashboard' }) },
  goControl() { wx.switchTab({ url: '/pages/control/control' }) },
})
