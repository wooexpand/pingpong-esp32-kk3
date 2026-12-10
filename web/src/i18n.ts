// Display strings for Swedish, English, and Chinese.
// The selected language is stored under pingpong-lang.
// None of these strings are sent to the board. The wire protocol is fixed English JSON.
export type Lang = 'sv' | 'en' | 'zh';

export type MsgKey =
  | 'notConnected'
  | 'connectedPwm'
  | 'connectedSim'
  | 'connectFailed'
  | 'stopSent'
  | 'stopUnconfirmed'
  | 'startOk'
  | 'startFailed'
  | 'linkLost'
  | 'hiddenStop'
  | 'notOwner';

type Copy = {
  language: string;
  tagline: string;
  connected: string;
  disconnected: string;
  title: string;
  lead: string;
  network: string;
  linkHeading: string;
  refresh: string;
  close: string;
  pwmOn: string;
  pwmOff: string;
  speedHeading: string;
  duty: string;
  upper: string;
  lower: string;
  presetNote: string;
  flat: string;
  topspin: string;
  backspin: string;
  custom: string;
  applied: string;
  errorState: string;
  notOwner: string;
  start: string;
  stop: string;
  state: string;
  running: string;
  stopped: string;
  received: string;
  uptime: string;
  footer: string;
  msg: Record<MsgKey, string>;
};

export const LANGS: { id: Lang; label: string }[] = [
  { id: 'sv', label: 'SV' },
  { id: 'en', label: 'EN' },
  { id: 'zh', label: '中文' },
];

const copy: Record<Lang, Copy> = {
  sv: {
    language: 'Språk',
    tagline: 'ESP32-S3 · PWM',
    connected: '● Ansluten',
    disconnected: '○ Ej ansluten',
    title: 'Övre och undre motor',
    lead: 'Anslut till ESP32-Wi-Fi. Motorerna startar bara när du trycker på Start.',
    network: 'Nätverk: PingPong-ESP32',
    linkHeading: 'Enhetsanslutning',
    refresh: 'Uppdatera',
    close: 'Stäng',
    pwmOn: 'PWM är redo. Procent är styrsignal, inte uppmätt varvtal.',
    pwmOff: 'PWM-initiering misslyckades. Motorerna är stoppade.',
    speedHeading: 'Motorstyrning',
    duty: '0–100 % PWM',
    upper: 'Övre motor',
    lower: 'Undre motor',
    presetNote: 'Förinställningarna är första testvärden och ska kalibreras.',
    flat: 'Flat 70/70',
    topspin: 'Topspin 95/55',
    backspin: 'Backspin 55/95',
    custom: 'Egen',
    applied: 'PWM ute, övre / undre',
    errorState: 'FEL',
    notOwner: 'En annan enhet styr. Anslut igen för att ta över.',
    start: '▶ Starta',
    stop: '■ STOPP',
    state: 'Enhetsstatus',
    running: 'KÖRS',
    stopped: 'STOPPAD',
    received: 'Målvärde övre / undre',
    uptime: 'Drifttid',
    footer: 'KK3 · prototyp · ingen industriell nödstoppsfunktion',
    msg: {
      notConnected: 'Inte ansluten till enheten',
      connectedPwm: 'Ansluten · motorerna är stoppade tills du trycker på Start',
      connectedSim: 'Ansluten · PWM är inte redo',
      connectFailed: 'Anslutningen misslyckades. Kontrollera ESP32-Wi-Fi.',
      stopSent: 'STOPP bekräftat av enheten',
      stopUnconfirmed: 'STOPP bekräftades inte. Kontrollera enheten.',
      startOk: 'Enheten kör. PWM följer reglagen.',
      startFailed: 'Starten misslyckades. Anslut först till ESP32-Wi-Fi.',
      linkLost: 'Kommunikationen bröts. Enheten stoppar motorerna.',
      hiddenStop: 'Sidan är i bakgrunden. Stopp har begärts.',
      notOwner: 'Den här sidan styr inte. Ladda om för en ny session.',
    },
  },
  en: {
    language: 'Language',
    tagline: 'ESP32-S3 · PWM',
    connected: '● Connected',
    disconnected: '○ Disconnected',
    title: 'Upper and lower motors',
    lead: 'Join the ESP32 Wi-Fi. The motors run only after you press Start.',
    network: 'Network: PingPong-ESP32',
    linkHeading: 'Device link',
    refresh: 'Refresh',
    close: 'Close',
    pwmOn: 'PWM is ready. Percent is the control value, not measured RPM.',
    pwmOff: 'PWM setup failed. Both motors stay stopped.',
    speedHeading: 'Motor control',
    duty: '0–100% PWM',
    upper: 'Upper Motor',
    lower: 'Lower Motor',
    presetNote: 'Presets are first-test values and still need real launch calibration.',
    flat: 'Flat 70/70',
    topspin: 'Topspin 95/55',
    backspin: 'Backspin 55/95',
    custom: 'Custom',
    applied: 'PWM output, upper / lower',
    errorState: 'ERROR',
    notOwner: 'Another device holds control. Reconnect to take a new session.',
    start: '▶ Start',
    stop: '■ STOP',
    state: 'Device state',
    running: 'RUNNING',
    stopped: 'STOPPED',
    received: 'Target upper / lower',
    uptime: 'Uptime',
    footer: 'KK3 · prototype · not an industrial emergency stop',
    msg: {
      notConnected: 'Not connected to the device',
      connectedPwm: 'Connected · motors stay stopped until you press Start',
      connectedSim: 'Connected · PWM is not ready',
      connectFailed: 'Connection failed. Check the ESP32 Wi-Fi.',
      stopSent: 'STOP confirmed by the device',
      stopUnconfirmed: 'STOP was not confirmed. Check the device.',
      startOk: 'The device is running. PWM follows the sliders.',
      startFailed: 'Start failed. Connect to the ESP32 Wi-Fi first.',
      linkLost: 'Link lost. The device stops both motors.',
      hiddenStop: 'Page moved to the background. Stop was requested.',
      notOwner: 'This page does not hold control. Reload to open a new session.',
    },
  },
  zh: {
    language: '语言',
    tagline: 'ESP32-S3 · PWM',
    connected: '● 已连接',
    disconnected: '○ 未连接',
    title: '上电机与下电机',
    lead: '连接 ESP32 的 Wi-Fi。只有按下开始后，电机才会转动。',
    network: '网络：PingPong-ESP32',
    linkHeading: '设备连接',
    refresh: '刷新状态',
    close: '关闭',
    pwmOn: 'PWM 已就绪。百分比是控制量，不是测到的转速。',
    pwmOff: 'PWM 初始化失败，两台电机保持停止。',
    speedHeading: '电机控制',
    duty: '0–100% PWM',
    upper: '上电机',
    lower: '下电机',
    presetNote: '预设只是初步试验值，需要用真实发球校准。',
    flat: '平射 70/70',
    topspin: '上旋 95/55',
    backspin: '下旋 55/95',
    custom: '自定义',
    applied: '实际 PWM，上 / 下',
    errorState: '错误',
    notOwner: '另一台设备正在控制。重新连接后才能取得控制权。',
    start: '▶ 开始',
    stop: '■ 停止',
    state: '设备状态',
    running: '运行中',
    stopped: '已停止',
    received: '目标值 上 / 下',
    uptime: '运行时间',
    footer: 'KK3 · 原型 · 不是工业级急停',
    msg: {
      notConnected: '尚未连接设备',
      connectedPwm: '已连接 · 按下开始之前电机保持停止',
      connectedSim: '已连接 · PWM 未就绪',
      connectFailed: '连接失败，请检查 ESP32 Wi-Fi',
      stopSent: '设备已确认停止',
      stopUnconfirmed: '停止请求未确认，请检查设备',
      startOk: '设备正在运行，PWM 跟随滑块。',
      startFailed: '启动失败：请先连接 ESP32 Wi-Fi',
      linkLost: '通信中断。设备会停止两台电机。',
      hiddenStop: '页面进入后台：已请求停止',
      notOwner: '这个页面没有控制权。重新加载以建立新会话。',
    },
  },
};

const STORAGE_KEY = 'pingpong-lang';

// A saved choice wins. Otherwise follow the browser language, then English.
export function readLang(): Lang {
  const saved = localStorage.getItem(STORAGE_KEY);
  if (saved === 'sv' || saved === 'en' || saved === 'zh') return saved;
  const nav = navigator.language.toLowerCase();
  if (nav.startsWith('sv')) return 'sv';
  if (nav.startsWith('zh')) return 'zh';
  return 'en';
}

export function storeLang(lang: Lang) {
  localStorage.setItem(STORAGE_KEY, lang);
  document.documentElement.lang = lang === 'zh' ? 'zh-CN' : lang;
}

export function text(lang: Lang): Copy {
  return copy[lang];
}
