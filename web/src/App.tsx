// KK3 launcher page.
// Port 81 carries the control socket. The first connection owns the motors;
// every later tab can watch status and is rejected if it sends a command.
// The owner sends a heartbeat every 500 ms. The firmware stops the wheels
// if that heartbeat is missing for 2000 ms. Hiding this tab sends stop as well.
import { memo, useCallback, useEffect, useRef, useState } from 'react';
import { LANGS, MsgKey, readLang, storeLang, text, type Lang } from './i18n';
import { Mode, PRESETS, modeOf } from './presets';

type RunState = 'disconnected' | 'stopped' | 'running' | 'error';

type DeviceStatus = {
  connected: boolean;
  state: RunState;
  running: boolean;
  motor1: number;
  motor2: number;
  applied1: number;
  applied2: number;
  uptime_ms: number;
  outputs_enabled: boolean;
  owner: boolean;
};

type HelloMsg = { t: 'hello'; id: number; ctrl: number };
type StatusMsg = {
  t: 'status';
  state?: 'stopped' | 'running' | 'error';
  running: boolean;
  a: number;
  b: number;
  au?: number;
  al?: number;
  pwm: boolean;
  ctrl?: number;
  up: number;
};
type RejectMsg = { t: 'reject' };

const EMPTY: DeviceStatus = {
  connected: false, state: 'disconnected', running: false,
  motor1: 0, motor2: 0, applied1: 0, applied2: 0,
  uptime_ms: 0, outputs_enabled: false, owner: false,
};

const HEARTBEAT_MS = 500;

// Vite dev uses the proxy on the page origin. On the board the socket is
// the soft-AP address, port 81, beside the HTTP server on port 80.
function socketUrl() {
  const proto = location.protocol === 'https:' ? 'wss:' : 'ws:';
  if (import.meta.env.DEV) return `${proto}//${location.host}/ws`;
  return `${proto}//${location.hostname}:81/`;
}

const BrightnessSlider = memo(function BrightnessSlider({
  id, label, value, disabled, onChange,
}: {
  id: string;
  label: string;
  value: number;
  disabled: boolean;
  onChange: (value: number) => void;
}) {
  return <div className="motor">
    <label htmlFor={id}>{label} <strong>{value}%</strong></label>
    <input id={id} type="range" min={0} max={100} step={1} value={value} disabled={disabled} onChange={event => onChange(Number(event.target.value))} />
    <div className="scale"><span>0%</span><span>100%</span></div>
  </div>;
});

export default function App() {
  const [upper, setUpper] = useState<number>(PRESETS.flat.upper);
  const [lower, setLower] = useState<number>(PRESETS.flat.lower);
  const [status, setStatus] = useState<DeviceStatus>(EMPTY);
  const [message, setMessage] = useState<MsgKey>('notConnected');
  const [lang, setLang] = useState<Lang>(readLang);
  const [busy, setBusy] = useState(false);
  const [linkOpen, setLinkOpen] = useState(false);
  const [attempt, setAttempt] = useState(0);
  // Latest slider pair, read from socket callbacks without waiting for a render.
  // upper/lower state is only the number painted on the slider.
  const desired = useRef<{ upper: number; lower: number }>({ upper: PRESETS.flat.upper, lower: PRESETS.flat.lower });
  const running = useRef(false);
  const owner = useRef(false);
  const myId = useRef<number | null>(null);
  const socket = useRef<WebSocket | null>(null);
  const sendTimer = useRef<number | null>(null);
  const lastSent = useRef(0);
  // Stays set until a status frame confirms the new running flag.
  const pending = useRef<'start' | 'stop' | null>(null);

  const send = useCallback((body: string) => {
    const ws = socket.current;
    if (ws && ws.readyState === WebSocket.OPEN) ws.send(body);
  }, []);

  const flushLevel = useCallback(() => {
    sendTimer.current = null;
    if (!owner.current) return;
    lastSent.current = performance.now();
    const { upper: a, lower: b } = desired.current;
    send(`{"t":"level","a":${a},"b":${b}}`);
  }, [send]);

  // At most one level frame per 30 ms. Extra slider events collapse into
  // the newest desired pair, not the value from when the timer was armed.
  const scheduleLevel = useCallback(() => {
    if (!owner.current) return;
    if (sendTimer.current != null) return;
    const wait = 30 - (performance.now() - lastSent.current);
    if (wait <= 0) flushLevel();
    else sendTimer.current = window.setTimeout(flushLevel, wait);
  }, [flushLevel]);

  const changeMotor = useCallback((which: 'upper' | 'lower', value: number) => {
    if (which === 'upper') {
      desired.current.upper = value;
      setUpper(value);
    } else {
      desired.current.lower = value;
      setLower(value);
    }
    scheduleLevel();
  }, [scheduleLevel]);

  const changeUpper = useCallback((value: number) => changeMotor('upper', value), [changeMotor]);
  const changeLower = useCallback((value: number) => changeMotor('lower', value), [changeMotor]);

  const stop = useCallback(() => {
    if (!socket.current || socket.current.readyState !== WebSocket.OPEN || !owner.current) {
      setMessage('stopUnconfirmed');
      return;
    }
    pending.current = 'stop';
    setBusy(true);
    send('{"t":"stop"}');
  }, [send]);

  const start = useCallback(() => {
    if (!socket.current || socket.current.readyState !== WebSocket.OPEN || !owner.current) {
      setMessage('startFailed');
      return;
    }
    pending.current = 'start';
    setBusy(true);
    const { upper: a, lower: b } = desired.current;
    send(`{"t":"start","a":${a},"b":${b}}`);
  }, [send]);

  // Bumping attempt tears this effect down and opens a new socket.
  // Cleanup closes the previous one so two connections never overlap.
  useEffect(() => {
    let closed = false;
    let retry = 0;
    const ws = new WebSocket(socketUrl());
    socket.current = ws;
    myId.current = null;
    owner.current = false;

    ws.onmessage = event => {
      if (closed || typeof event.data !== 'string') return;
      let msg: HelloMsg | StatusMsg | RejectMsg;
      try { msg = JSON.parse(event.data) as HelloMsg | StatusMsg | RejectMsg; } catch { return; }
      if (msg.t === 'hello') {
        myId.current = msg.id;
        owner.current = msg.id === msg.ctrl;
        return;
      }
      if (msg.t === 'reject') {
        setMessage('notOwner');
        setBusy(false);
        pending.current = null;
        return;
      }
      if (msg.t !== 'status') return;
      const isOwner = myId.current !== null && msg.ctrl === myId.current;
      owner.current = isOwner;
      running.current = msg.running;
      const state: RunState = msg.state === 'error' ? 'error' : msg.running ? 'running' : 'stopped';
      setStatus({
        connected: true,
        state,
        running: msg.running,
        motor1: msg.a,
        motor2: msg.b,
        applied1: msg.au ?? 0,
        applied2: msg.al ?? 0,
        uptime_ms: msg.up,
        outputs_enabled: msg.pwm,
        owner: isOwner,
      });
      if (!isOwner) setMessage('notOwner');
      else if (!msg.pwm) setMessage('connectedSim');
      else if (pending.current == null) setMessage(msg.running ? 'startOk' : 'connectedPwm');
      // Clear the in-flight start/stop only after the board echoes the new
      // running flag. A start that the firmware ignores leaves the button busy
      // until a later stop is confirmed.
      if (pending.current === 'start' && msg.running) {
        pending.current = null;
        setBusy(false);
        setMessage('startOk');
      } else if (pending.current === 'stop' && !msg.running) {
        pending.current = null;
        setBusy(false);
        setMessage('stopSent');
      }
    };
    ws.onerror = () => { if (!closed) ws.close(); };
    ws.onclose = () => {
      if (closed) return;
      const wasRunning = running.current;
      running.current = false;
      owner.current = false;
      myId.current = null;
      pending.current = null;
      setBusy(false);
      setStatus(EMPTY);
      setMessage(wasRunning ? 'linkLost' : 'connectFailed');
      retry = window.setTimeout(() => { if (!closed) setAttempt(value => value + 1); }, 2000);
    };

    return () => {
      closed = true;
      window.clearTimeout(retry);
      if (sendTimer.current != null) window.clearTimeout(sendTimer.current);
      sendTimer.current = null;
      ws.close();
      if (socket.current === ws) socket.current = null;
    };
  }, [attempt]);

  // View-only tabs must not heartbeat. Their traffic would keep the
  // watchdog fed after the operator's page has gone.
  useEffect(() => {
    const id = window.setInterval(() => {
      if (!owner.current || !socket.current || socket.current.readyState !== WebSocket.OPEN) return;
      send('{"t":"hb"}');
    }, HEARTBEAT_MS);
    return () => window.clearInterval(id);
  }, [send]);

  // A locked phone or a background tab is not an operator. Ask the board
  // to stop. If this send is lost, the firmware watchdog still expires.
  useEffect(() => {
    const hide = () => { if (document.hidden && running.current) stop(); };
    document.addEventListener('visibilitychange', hide);
    return () => document.removeEventListener('visibilitychange', hide);
  }, [stop]);

  useEffect(() => { storeLang(lang); }, [lang]);

  useEffect(() => {
    if (!linkOpen) return;
    const onKey = (event: KeyboardEvent) => { if (event.key === 'Escape') setLinkOpen(false); };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [linkOpen]);

  const applyPreset = (next: { upper: number; lower: number }) => {
    desired.current = { upper: next.upper, lower: next.lower };
    setUpper(next.upper);
    setLower(next.lower);
    scheduleLevel();
  };

  const online = status.connected;
  const canControl = online && status.owner && status.state !== 'error';
  const mode: Mode = modeOf(upper, lower);
  const t = text(lang);
  const choose = (next: Lang) => { setLang(next); storeLang(next); };
  const stateLabel = !online ? t.disconnected : status.state === 'error' ? t.errorState : status.running ? t.running : t.stopped;
  return <main className="shell">
    <header>
      <div className="top"><div className="brand"><img src="/icons/icon-192.png" alt=""/><div><h1>KK3</h1><span>{t.tagline}</span></div></div><button type="button" className={`pill ${online ? 'ok' : ''}`} aria-haspopup="dialog" aria-expanded={linkOpen} onClick={() => setLinkOpen(true)}>{online ? t.connected : t.disconnected}</button></div>
      <div className="langs" role="group" aria-label={t.language}>{LANGS.map(item => <button key={item.id} type="button" className={item.id === lang ? 'on' : ''} aria-pressed={item.id === lang} onClick={() => choose(item.id)}>{item.label}</button>)}</div>
    </header>
    <section className="hero"><p className="eyebrow">KK3 / PROTOTYPE</p><h2>{t.title}</h2><p>{t.lead}</p><div className="network">{t.network} <span>192.168.4.1</span></div></section>
    {linkOpen && <div className="overlay" onClick={() => setLinkOpen(false)}><section className="panel dialog" role="dialog" aria-modal="true" aria-labelledby="link-title" onClick={event => event.stopPropagation()}><div className="panelhead"><h3 id="link-title">{t.linkHeading}</h3><div className="dialog-actions"><button type="button" className="quiet" onClick={() => setAttempt(value => value + 1)}>{t.refresh}</button><button type="button" className="quiet" onClick={() => setLinkOpen(false)}>{t.close}</button></div></div><p className="hint">{t.msg[message]}</p><p className="small">{status.outputs_enabled ? t.pwmOn : t.pwmOff}</p>{!status.owner && online && <p className="small">{t.notOwner}</p>}</section></div>}
    <section className="panel controls"><div className="panelhead"><h3>{t.speedHeading}</h3><span className="small">{t.duty}</span></div>
      <BrightnessSlider id="upper" label={t.upper} value={upper} disabled={!canControl} onChange={changeUpper} />
      <BrightnessSlider id="lower" label={t.lower} value={lower} disabled={!canControl} onChange={changeLower} />
      <p className="small">{t.presetNote}</p>
      <div className="presets">
        <button type="button" className={mode === 'flat' ? 'on' : ''} disabled={!canControl} onClick={() => applyPreset(PRESETS.flat)}>{t.flat}</button>
        <button type="button" className={mode === 'topspin' ? 'on' : ''} disabled={!canControl} onClick={() => applyPreset(PRESETS.topspin)}>{t.topspin}</button>
        <button type="button" className={mode === 'backspin' ? 'on' : ''} disabled={!canControl} onClick={() => applyPreset(PRESETS.backspin)}>{t.backspin}</button>
        <button type="button" className={mode === 'custom' ? 'on' : ''} disabled>{t.custom}</button>
      </div>
      <div className="actions"><button className="start" disabled={!canControl || busy || status.running} onClick={start}>{t.start}</button><button className="stop" disabled={!canControl} onClick={stop}>{t.stop}</button></div>
    </section>
    <section className="panel stats"><div><span>{t.state}</span><strong>{stateLabel}</strong></div><div><span>{t.received}</span><strong>{status.motor1}% / {status.motor2}%</strong></div><div><span>{t.applied}</span><strong>{status.applied1}% / {status.applied2}%</strong></div></section>
    <footer>{t.footer}</footer>
  </main>;
}
