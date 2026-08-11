/**
 * settings.js - 参数设置：项目所有参数展示 + 天气城市配置
 */
const api = require('../../utils/api')
const { SCREEN_COMMANDS, TASKS } = require('../../utils/constants')
const app = getApp()

// 省份→城市 二级数据
const PROVINCES = [
  { name: '北京', cities: [{ name: '北京', pinyin: 'beijing' }] },
  { name: '上海', cities: [{ name: '上海', pinyin: 'shanghai' }] },
  { name: '天津', cities: [{ name: '天津', pinyin: 'tianjin' }] },
  { name: '重庆', cities: [{ name: '重庆', pinyin: 'chongqing' }] },
  { name: '广东', cities: [
    { name: '广州', pinyin: 'guangzhou' }, { name: '深圳', pinyin: 'shenzhen' },
    { name: '东莞', pinyin: 'dongguan' }, { name: '佛山', pinyin: 'foshan' },
    { name: '珠海', pinyin: 'zhuhai' }, { name: '惠州', pinyin: 'huizhou' },
    { name: '中山', pinyin: 'zhongshan' }, { name: '汕头', pinyin: 'shantou' },
    { name: '湛江', pinyin: 'zhanjiang' }, { name: '江门', pinyin: 'jiangmen' },
    { name: '肇庆', pinyin: 'zhaoqing' }, { name: '茂名', pinyin: 'maoming' },
    { name: '韶关', pinyin: 'shaoguan' }, { name: '梅州', pinyin: 'meizhou' },
  ]},
  { name: '浙江', cities: [
    { name: '杭州', pinyin: 'hangzhou' }, { name: '宁波', pinyin: 'ningbo' },
    { name: '温州', pinyin: 'wenzhou' }, { name: '嘉兴', pinyin: 'jiaxing' },
    { name: '湖州', pinyin: 'huzhou' }, { name: '绍兴', pinyin: 'shaoxing' },
    { name: '金华', pinyin: 'jinhua' }, { name: '台州', pinyin: 'taizhou' },
    { name: '舟山', pinyin: 'zhoushan' }, { name: '丽水', pinyin: 'lishui' },
  ]},
  { name: '江苏', cities: [
    { name: '南京', pinyin: 'nanjing' }, { name: '苏州', pinyin: 'suzhou' },
    { name: '无锡', pinyin: 'wuxi' }, { name: '常州', pinyin: 'changzhou' },
    { name: '南通', pinyin: 'nantong' }, { name: '徐州', pinyin: 'xuzhou' },
    { name: '扬州', pinyin: 'yangzhou' }, { name: '镇江', pinyin: 'zhenjiang' },
    { name: '盐城', pinyin: 'yancheng' }, { name: '泰州', pinyin: 'taizhou' },
    { name: '淮安', pinyin: 'huaian' }, { name: '连云港', pinyin: 'lianyungang' },
  ]},
  { name: '山东', cities: [
    { name: '济南', pinyin: 'jinan' }, { name: '青岛', pinyin: 'qingdao' },
    { name: '烟台', pinyin: 'yantai' }, { name: '潍坊', pinyin: 'weifang' },
    { name: '威海', pinyin: 'weihai' }, { name: '临沂', pinyin: 'linyi' },
    { name: '淄博', pinyin: 'zibo' }, { name: '济宁', pinyin: 'jining' },
    { name: '泰安', pinyin: 'taian' }, { name: '日照', pinyin: 'rizhao' },
    { name: '菏泽', pinyin: 'heze' }, { name: '德州', pinyin: 'dezhou' },
    { name: '聊城', pinyin: 'liaocheng' }, { name: '滨州', pinyin: 'binzhou' },
  ]},
  { name: '福建', cities: [
    { name: '福州', pinyin: 'fuzhou' }, { name: '厦门', pinyin: 'xiamen' },
    { name: '泉州', pinyin: 'quanzhou' }, { name: '漳州', pinyin: 'zhangzhou' },
    { name: '莆田', pinyin: 'putian' }, { name: '龙岩', pinyin: 'longyan' },
    { name: '宁德', pinyin: 'ningde' }, { name: '三明', pinyin: 'sanming' },
  ]},
  { name: '四川', cities: [
    { name: '成都', pinyin: 'chengdu' }, { name: '绵阳', pinyin: 'mianyang' },
    { name: '德阳', pinyin: 'deyang' }, { name: '宜宾', pinyin: 'yibin' },
    { name: '南充', pinyin: 'nanchong' }, { name: '泸州', pinyin: 'luzhou' },
    { name: '乐山', pinyin: 'leshan' }, { name: '达州', pinyin: 'dazhou' },
  ]},
  { name: '湖北', cities: [
    { name: '武汉', pinyin: 'wuhan' }, { name: '宜昌', pinyin: 'yichang' },
    { name: '襄阳', pinyin: 'xiangyang' }, { name: '荆州', pinyin: 'jingzhou' },
    { name: '黄石', pinyin: 'huangshi' }, { name: '十堰', pinyin: 'shiyan' },
    { name: '鄂州', pinyin: 'ezhou' }, { name: '孝感', pinyin: 'xiaogan' },
  ]},
  { name: '湖南', cities: [
    { name: '长沙', pinyin: 'changsha' }, { name: '株洲', pinyin: 'zhuzhou' },
    { name: '湘潭', pinyin: 'xiangtan' }, { name: '衡阳', pinyin: 'hengyang' },
    { name: '岳阳', pinyin: 'yueyang' }, { name: '常德', pinyin: 'changde' },
    { name: '张家界', pinyin: 'zhangjiajie' }, { name: '郴州', pinyin: 'chenzhou' },
  ]},
  { name: '河南', cities: [
    { name: '郑州', pinyin: 'zhengzhou' }, { name: '洛阳', pinyin: 'luoyang' },
    { name: '开封', pinyin: 'kaifeng' }, { name: '南阳', pinyin: 'nanyang' },
    { name: '新乡', pinyin: 'xinxiang' }, { name: '信阳', pinyin: 'xinyang' },
    { name: '安阳', pinyin: 'anyang' }, { name: '许昌', pinyin: 'xuchang' },
  ]},
  { name: '河北', cities: [
    { name: '石家庄', pinyin: 'shijiazhuang' }, { name: '唐山', pinyin: 'tangshan' },
    { name: '保定', pinyin: 'baoding' }, { name: '邯郸', pinyin: 'handan' },
    { name: '秦皇岛', pinyin: 'qinhuangdao' }, { name: '廊坊', pinyin: 'langfang' },
    { name: '沧州', pinyin: 'cangzhou' }, { name: '张家口', pinyin: 'zhangjiakou' },
  ]},
  { name: '辽宁', cities: [
    { name: '沈阳', pinyin: 'shenyang' }, { name: '大连', pinyin: 'dalian' },
    { name: '鞍山', pinyin: 'anshan' }, { name: '锦州', pinyin: 'jinzhou' },
    { name: '丹东', pinyin: 'dandong' }, { name: '营口', pinyin: 'yingkou' },
    { name: '盘锦', pinyin: 'panjin' }, { name: '葫芦岛', pinyin: 'huludao' },
  ]},
  { name: '吉林', cities: [
    { name: '长春', pinyin: 'changchun' }, { name: '吉林', pinyin: 'jilin' },
    { name: '延吉', pinyin: 'yanji' }, { name: '四平', pinyin: 'siping' },
  ]},
  { name: '黑龙江', cities: [
    { name: '哈尔滨', pinyin: 'haerbin' }, { name: '齐齐哈尔', pinyin: 'qiqihaer' },
    { name: '大庆', pinyin: 'daqing' }, { name: '牡丹江', pinyin: 'mudanjiang' },
  ]},
  { name: '陕西', cities: [
    { name: '西安', pinyin: 'xian' }, { name: '咸阳', pinyin: 'xianyang' },
    { name: '宝鸡', pinyin: 'baoji' }, { name: '汉中', pinyin: 'hanzhong' },
    { name: '延安', pinyin: 'yanan' }, { name: '榆林', pinyin: 'yulin' },
  ]},
  { name: '山西', cities: [
    { name: '太原', pinyin: 'taiyuan' }, { name: '大同', pinyin: 'datong' },
    { name: '临汾', pinyin: 'linfen' }, { name: '运城', pinyin: 'yuncheng' },
    { name: '晋中', pinyin: 'jinzhong' }, { name: '长治', pinyin: 'changzhi' },
  ]},
  { name: '安徽', cities: [
    { name: '合肥', pinyin: 'hefei' }, { name: '芜湖', pinyin: 'wuhu' },
    { name: '蚌埠', pinyin: 'bengbu' }, { name: '安庆', pinyin: 'anqing' },
    { name: '黄山', pinyin: 'huangshan' }, { name: '马鞍山', pinyin: 'maanshan' },
  ]},
  { name: '江西', cities: [
    { name: '南昌', pinyin: 'nanchang' }, { name: '九江', pinyin: 'jiujiang' },
    { name: '赣州', pinyin: 'ganzhou' }, { name: '景德镇', pinyin: 'jingdezhen' },
    { name: '上饶', pinyin: 'shangrao' }, { name: '宜春', pinyin: 'yichun' },
  ]},
  { name: '云南', cities: [
    { name: '昆明', pinyin: 'kunming' }, { name: '大理', pinyin: 'dali' },
    { name: '丽江', pinyin: 'lijiang' }, { name: '西双版纳', pinyin: 'xishuangbanna' },
    { name: '玉溪', pinyin: 'yuxi' }, { name: '曲靖', pinyin: 'qujing' },
  ]},
  { name: '贵州', cities: [
    { name: '贵阳', pinyin: 'guiyang' }, { name: '遵义', pinyin: 'zunyi' },
    { name: '安顺', pinyin: 'anshun' }, { name: '毕节', pinyin: 'bijie' },
  ]},
  { name: '广西', cities: [
    { name: '南宁', pinyin: 'nanning' }, { name: '桂林', pinyin: 'guilin' },
    { name: '柳州', pinyin: 'liuzhou' }, { name: '北海', pinyin: 'beihai' },
    { name: '梧州', pinyin: 'wuzhou' },
  ]},
  { name: '海南', cities: [
    { name: '海口', pinyin: 'haikou' }, { name: '三亚', pinyin: 'sanya' },
  ]},
  { name: '甘肃', cities: [
    { name: '兰州', pinyin: 'lanzhou' }, { name: '敦煌', pinyin: 'dunhuang' },
    { name: '天水', pinyin: 'tianshui' }, { name: '酒泉', pinyin: 'jiuquan' },
  ]},
  { name: '青海', cities: [
    { name: '西宁', pinyin: 'xining' }, { name: '格尔木', pinyin: 'geermu' },
  ]},
  { name: '宁夏', cities: [
    { name: '银川', pinyin: 'yinchuan' }, { name: '石嘴山', pinyin: 'shizuishan' },
  ]},
  { name: '新疆', cities: [
    { name: '乌鲁木齐', pinyin: 'wulumuqi' }, { name: '喀什', pinyin: 'kashi' },
    { name: '伊犁', pinyin: 'yili' }, { name: '克拉玛依', pinyin: 'kelamayi' },
  ]},
  { name: '西藏', cities: [
    { name: '拉萨', pinyin: 'lasa' }, { name: '日喀则', pinyin: 'rikaze' },
  ]},
  { name: '内蒙古', cities: [
    { name: '呼和浩特', pinyin: 'huhehaote' }, { name: '包头', pinyin: 'baotou' },
    { name: '鄂尔多斯', pinyin: 'eerduosi' }, { name: '赤峰', pinyin: 'chifeng' },
  ]},
  { name: '香港', cities: [{ name: '香港', pinyin: 'hongkong' }] },
  { name: '澳门', cities: [{ name: '澳门', pinyin: 'macau' }] },
  { name: '台湾', cities: [
    { name: '台北', pinyin: 'taipei' }, { name: '高雄', pinyin: 'gaoxiong' },
    { name: '台中', pinyin: 'taichung' },
  ]},
]

Page({
  data: {
    connected: false,
    deviceIP: '',
    weatherCity: 'beijing',
    weatherCityName: '北京',
    provinceList: PROVINCES.map(p => p.name),
    provinceIndex: 0,
    cityList: PROVINCES[0].cities.map(c => c.name),
    cityIndex: 0,
    screenCommands: Object.values(SCREEN_COMMANDS),
    tasks: TASKS,
    deviceConfig: null,
  },

  onLoad() {
    const pinyin = wx.getStorageSync('weather_city') || 'beijing'
    // 找到对应省份和城市
    let provIdx = 0, cityIdx = 0
    PROVINCES.forEach((p, pi) => {
      p.cities.forEach((c, ci) => {
        if (c.pinyin === pinyin) { provIdx = pi; cityIdx = ci }
      })
    })
    const city = PROVINCES[provIdx].cities[cityIdx]
    this.setData({
      connected: app.globalData.connected,
      deviceIP: app.globalData.deviceIP,
      weatherCity: pinyin,
      weatherCityName: city.name,
      provinceIndex: provIdx,
      cityList: PROVINCES[provIdx].cities.map(c => c.name),
      cityIndex: cityIdx,
      deviceConfig: app.globalData.deviceConfig,
    })
    app.onConnectionChange((c) => this.setData({ connected: c }))
    app.onDataUpdate((d) => { if (d.deviceConfig) this.setData({ deviceConfig: d.deviceConfig }) })

    if (app.globalData.connected) this.loadConfig()
  },

  async loadConfig() {
    try {
      const cfg = await api.getConfig()
      if (cfg) this.setData({ deviceConfig: cfg })
    } catch (e) { /* silent */ }
  },

  onProvinceSelect(e) {
    const idx = e.detail.value
    const cities = PROVINCES[idx].cities
    this.setData({
      provinceIndex: idx,
      cityList: cities.map(c => c.name),
      cityIndex: 0,
    })
  },

  onCitySelect(e) {
    const provIdx = this.data.provinceIndex
    const cityIdx = e.detail.value
    const city = PROVINCES[provIdx].cities[cityIdx]
    this.setData({
      cityIndex: cityIdx,
      weatherCity: city.pinyin,
      weatherCityName: city.name,
    })
    wx.setStorageSync('weather_city', city.pinyin)
    wx.showToast({ title: '已选择: ' + city.name, icon: 'success' })
    const sync = require('../../utils/sync')
    sync.syncAll(city.pinyin).catch(() => {})
  },

  onIPInput(e) { this.setData({ deviceIP: e.detail.value }) },

  async onConnect() {
    const ip = this.data.deviceIP.trim()
    if (!ip) { wx.showToast({ title: '请输入IP', icon: 'none' }); return }
    const ok = await app.connectDevice(ip)
    this.setData({ connected: ok })
    if (ok) { this.loadConfig(); wx.showToast({ title: '已连接', icon: 'success' }) }
    else wx.showToast({ title: '连接失败', icon: 'none' })
  },
})
