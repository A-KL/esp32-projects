const WS_URL = `ws://${location.hostname || '192.168.4.1'}:81/`;
const SEND_INTERVAL_MS = 50;   // max 20 updates per second
const DEADZONE = 0.05;

let ws = null;
// Only the board's WebSocket client #0 controls: the board says so with {"role":"control"}.
// Everyone else is a viewer: their sticks stay disabled and show the controller's forwarded axes.
let isController = false;
let lastSent = '';
let lastSendTime = 0;

// Some gamepads (non-"standard" mapping) report the D-pad as one "hat" axis:
// 8 directions as steps of 2/7 from -1 (up) clockwise to 1 (up-left), and a value > 1 when released.
// An axis is treated as a hat once it reports a value outside [-1, 1].
const HAT_DIRS = [[0,-1],[1,-1],[1,0],[1,1],[0,1],[-1,1],[-1,0],[-1,-1]];
let hatAxes = new Set();
let padId = null;

function decodeHat(v) {
  if (Math.abs(v) > 1.05) return [0, 0];   // released
  const step = Math.round((v + 1) * 3.5);
  return HAT_DIRS[((step % 8) + 8) % 8];
}

function setWsState(connected, text) {
  document.getElementById('wsDot').classList.toggle('on', connected);
  document.getElementById('wsPill').classList.toggle('ok', connected);
  document.getElementById('wsState').textContent = text;
}

// MPU6050 panel. The board sends {"mpu":{"online":true,"yaw":..,"pitch":..,"roll":..}}
// every 200 ms, or {"mpu":{"online":false}} every 5 s while the sensor isn't found.
const MPU_RANGES = { Yaw: 180, Pitch: 90, Roll: 180 };

function setMpuPill(connected) {
  document.getElementById('mpuDot').classList.toggle('on', connected);
  document.getElementById('mpuPill').classList.toggle('ok', connected);
  document.getElementById('mpuState').textContent = connected ? 'connected' : 'disconnected';
}

function setMpuOffline(text) {
  setMpuPill(false);
  document.getElementById('mpu').classList.add('offline');
  document.getElementById('mpuMsg').textContent = text;
}

function renderMpu(m) {
  if (!m.online) {
    setMpuOffline('MPU6050 offline: sensor not found, retrying...');
    return;
  }
  setMpuPill(true);
  document.getElementById('mpu').classList.remove('offline');
  for (const [name, range] of Object.entries(MPU_RANGES)) {
    const deg = m[name.toLowerCase()];
    document.getElementById('mpu' + name).textContent = (deg >= 0 ? '+' : '') + deg.toFixed(1) + '\u00b0';
    const v = Math.max(-1, Math.min(1, deg / range));
    const fill = document.getElementById('mpu' + name + 'Bar');
    fill.style.left = (v < 0 ? 50 + v * 50 : 50) + '%';
    fill.style.width = Math.abs(v) * 50 + '%';
  }
}

function setRole(control) {
  isController = control;
  document.getElementById('rolePill').classList.toggle('ok', control);
  document.getElementById('roleDot').classList.toggle('on', control);
  document.getElementById('roleState').textContent = control ? 'controller' : 'view only';
  document.querySelectorAll('.stick').forEach((el) => {
    el.classList.toggle('disabled', !control);
    el.stick.reset();
  });
}

// Viewers: the controller's axes, forwarded by the board, move the (disabled) knobs
function showRemoteAxes(axes) {
  document.querySelectorAll('.stick').forEach((el) => {
    const i = STICK_AXES[el.dataset.stick];
    el.stick.show(Number(axes[i]) || 0, Number(axes[i + 1]) || 0);
  });
}

function onWsMessage(ev) {
  let msg;
  try { msg = JSON.parse(ev.data); } catch (e) { return; }
  if (msg.mpu) renderMpu(msg.mpu);
  if (msg.role) setRole(msg.role === 'control');
  if (msg.axes && !isController) showRemoteAxes(msg.axes);
}

function connectWs() {
  ws = new WebSocket(WS_URL);
  ws.onopen = () => { setWsState(true, 'connected'); lastSent = ''; setMpuOffline('waiting for the board...'); };
  ws.onclose = () => {
    setWsState(false, 'disconnected, retrying...');
    setMpuOffline('MPU6050 offline: no connection to the board');
    setRole(false);
    setTimeout(connectWs, 1000);
  };
  ws.onmessage = onWsMessage;
  ws.onerror = () => ws.close();
}

function readPad() {
  const pads = navigator.getGamepads ? navigator.getGamepads() : [];
  for (const p of pads) if (p && p.connected) return p;
  return null;
}

function round(v) {
  if (Math.abs(v) < DEADZONE) return 0;
  return Math.round(v * 100) / 100;
}

function render(pad, axes, buttons, dpads) {
  document.getElementById('padDot').classList.toggle('on', !!pad);
  document.getElementById('padPill').classList.toggle('ok', !!pad);
  document.getElementById('padState').textContent = pad ? 'connected' : 'disconnected';
  document.getElementById('padName').textContent = pad ? pad.id : 'connect one and press any button';
  document.getElementById('gamepad').classList.toggle('nopad', !pad);

  const axesEl = document.getElementById('axes');
  if (axesEl.children.length !== axes.length) {
    axesEl.innerHTML = axes.map((_, i) =>
      `<div class="axis"><span class="n">Axis ${i}</span><span class="id"></span><div class="bar"><div></div></div></div>`).join('');
  }
  axes.forEach((v, i) => {
    const el = axesEl.children[i];
    v = Math.max(-1, Math.min(1, v));
    el.querySelector('.id').textContent = (v >= 0 ? '+' : '') + v.toFixed(2);
    const fill = el.querySelector('.bar > div');
    fill.style.left = (v < 0 ? 50 + v * 50 : 50) + '%';
    fill.style.width = Math.abs(v) * 50 + '%';
  });

  const dpadsEl = document.getElementById('dpads');
  if (dpadsEl.children.length !== dpads.length) {
    dpadsEl.innerHTML = dpads.map(() =>
      '<div class="dpad">' + [...Array(9)].map((_, k) => `<div${k === 4 ? ' class="c">DPAD' : '>'}</div>`).join('') + '</div>').join('');
  }
  dpads.forEach(([x, y], i) => {
    const cells = dpadsEl.children[i].children;
    cells[1].classList.toggle('on', y < 0);   // up
    cells[3].classList.toggle('on', x < 0);   // left
    cells[5].classList.toggle('on', x > 0);   // right
    cells[7].classList.toggle('on', y > 0);   // down
  });

  const btnEl = document.getElementById('buttons');
  if (btnEl.children.length !== buttons.length) {
    btnEl.innerHTML = buttons.map((_, i) => `<div class="btn">${i}</div>`).join('');
  }
  buttons.forEach((b, i) => btnEl.children[i].classList.toggle('on', b > 0));
}

function tick(now) {
  const pad = readPad();
  if ((pad ? pad.id : null) !== padId) { padId = pad ? pad.id : null; hatAxes = new Set(); }

  const axes = [], dpads = [];
  if (pad) {
    pad.axes.forEach((v, i) => { if (Math.abs(v) > 1.05) hatAxes.add(i); });
    pad.axes.forEach((v, i) => hatAxes.has(i) ? dpads.push(decodeHat(v)) : axes.push(round(v)));
  }
  const buttons = pad ? pad.buttons.map(b => round(b.value)) : [];
  render(pad, axes, buttons, dpads);

  if (pad && isController && ws && ws.readyState === WebSocket.OPEN && now - lastSendTime >= SEND_INTERVAL_MS) {
    const msg = JSON.stringify(dpads.length ? { axes, buttons, dpad: dpads[0] } : { axes, buttons });
    if (msg !== lastSent) {   // only send when something changed
      ws.send(msg);
      lastSent = msg;
      lastSendTime = now;
    }
  }
  requestAnimationFrame(tick);
}

window.addEventListener('gamepadconnected', e => console.log('Gamepad connected:', e.gamepad.id));
window.addEventListener('gamepaddisconnected', e => console.log('Gamepad disconnected:', e.gamepad.id));

// Camera stream: H.264 Annex-B byte stream from /h264, split into NAL units for Broadway
const videoState = document.getElementById('videoState');
const player = new Player({
  useWorker: true,                       // decode off the main thread
  workerFile: 'broadway/Decoder.js',     // the worker loads broadway/avc.wasm
  webgl: 'auto',
  size: { width: 800, height: 800 },     // resized to the stream on the first frame
});
document.getElementById('video').prepend(player.canvas);
const stat = document.getElementById('stat');
player.onPictureDecoded = () => {
  videoState.style.display = 'none';
  stat.textContent = 'LIVE';
  stat.classList.add('live');
};

function showVideoState(text) {
  videoState.textContent = text;
  videoState.style.display = 'flex';
  stat.textContent = 'OFFLINE';
  stat.classList.remove('live');
}

// Returns the index of the next 00 00 01 start code at or after pos, or -1
function findStartCode(buf, pos) {
  for (let i = pos; i + 2 < buf.length; i++) {
    if (buf[i] === 0 && buf[i + 1] === 0 && buf[i + 2] === 1) return i;
  }
  return -1;
}

async function connectVideo() {
  try {
    const resp = await fetch('/h264?t=' + Date.now(), { cache: 'no-store' });
    if (!resp.ok) throw new Error('HTTP ' + resp.status);
    const reader = resp.body.getReader();
    let pending = new Uint8Array(0);

    while (true) {
      const { value, done } = await reader.read();
      if (done) break;

      const buf = new Uint8Array(pending.length + value.length);
      buf.set(pending);
      buf.set(value, pending.length);

      // Each NAL unit runs from its start code to the next one; the last one may be incomplete
      let start = findStartCode(buf, 0);
      if (start < 0) { pending = buf; continue; }
      if (start > 0 && buf[start - 1] === 0) start--;        // 4-byte start code
      while (true) {
        let next = findStartCode(buf, start + 3);
        if (next < 0) break;
        if (buf[next - 1] === 0) next--;
        player.decode(buf.subarray(start, next));
        start = next;
      }
      pending = buf.slice(start);
    }
    throw new Error('stream ended');
  } catch (e) {
    console.log('Video stream:', e.message);
    showVideoState('camera unavailable, retrying...');
    setTimeout(connectVideo, 2000);
  }
}

// On-screen sticks, sent in the gamepad message format: {"axes":[lx,ly,rx,ry]}
// Axes 0/1 are the left stick and 2/3 the right one, as in the standard gamepad mapping.
// Values are -1..1 (two decimals): right is positive and up is negative, like a gamepad. Sent at most every SEND_INTERVAL_MS,
// and immediately (as zeros for that stick) when a stick is released.
const STICK_TRAVEL = 0.30;   // knob travel as a share of the base width
const STICK_AXES = { left: 0, right: 2 };   // index of the stick's x axis in "axes"

const screenAxes = [0, 0, 0, 0];
let screenSent = screenAxes.join();
let screenLastSend = 0;
let screenPending = null;

function sendScreenAxes(force) {
  if (screenAxes.join() === screenSent) return;
  const wait = SEND_INTERVAL_MS - (performance.now() - screenLastSend);
  if (!force && wait > 0) {
    // Too soon: send the latest values once the interval is over, so the final position isn't lost
    if (!screenPending) screenPending = setTimeout(() => { screenPending = null; sendScreenAxes(true); }, wait);
    return;
  }
  clearTimeout(screenPending);
  screenPending = null;
  if (isController && ws && ws.readyState === WebSocket.OPEN) {
    ws.send(JSON.stringify({ axes: screenAxes }));
    screenSent = screenAxes.join();
    screenLastSend = performance.now();
  }
}

function setupStick(el) {
  const name = el.dataset.stick;
  const axis = STICK_AXES[name];
  const knob = el.querySelector('.knob');
  const outX = document.getElementById(name + 'StickX');
  const outY = document.getElementById(name + 'StickY');
  let pointerId = null;

  function showValue(x, y) {
    outX.textContent = (x > 0 ? '+' : '') + x.toFixed(2);
    outY.textContent = (y > 0 ? '+' : '') + y.toFixed(2);
  }

  function setValue(x, y, force) {
    screenAxes[axis] = x;
    screenAxes[axis + 1] = y;
    showValue(x, y);
    sendScreenAxes(force);
  }

  // Used from outside: show(x, y) places the knob for a forwarded value (viewers),
  // reset() drops any drag in progress and centres the knob without sending anything
  el.stick = {
    show(x, y) {
      x = Math.max(-1, Math.min(1, x));
      y = Math.max(-1, Math.min(1, y));
      const travel = el.getBoundingClientRect().width * STICK_TRAVEL;
      knob.style.transform = (x || y) ? `translate(${x * travel}px, ${y * travel}px)` : '';
      showValue(Math.round(x * 100) / 100 || 0, Math.round(y * 100) / 100 || 0);
    },
    reset() {
      pointerId = null;
      el.classList.remove('active');
      screenAxes[axis] = screenAxes[axis + 1] = 0;
      knob.style.transform = '';
      showValue(0, 0);
    },
  };

  function move(e) {
    const r = el.getBoundingClientRect();
    const travel = r.width * STICK_TRAVEL;
    let dx = e.clientX - (r.left + r.width / 2);
    let dy = e.clientY - (r.top + r.height / 2);
    const dist = Math.hypot(dx, dy);
    if (dist > travel) { dx *= travel / dist; dy *= travel / dist; }
    knob.style.transform = `translate(${dx}px, ${dy}px)`;
    const round = (v) => Math.round(v * 100) / 100 || 0;   // || 0 turns -0 into 0
    setValue(round(dx / travel), round(dy / travel), false);
  }

  function release(e) {
    if (e.pointerId !== pointerId) return;
    pointerId = null;
    el.classList.remove('active');
    knob.style.transform = '';
    setValue(0, 0, true);
  }

  el.addEventListener('pointerdown', (e) => {
    if (!isController || pointerId !== null) return;   // viewers can't drag; one finger per stick
    pointerId = e.pointerId;
    try { el.setPointerCapture(pointerId); } catch (err) { /* keep tracking without capture */ }
    el.classList.add('active');
    move(e);
  });
  el.addEventListener('pointermove', (e) => { if (e.pointerId === pointerId) move(e); });
  el.addEventListener('pointerup', release);
  el.addEventListener('pointercancel', release);
}

document.querySelectorAll('.stick').forEach(setupStick);

connectWs();
connectVideo();
requestAnimationFrame(tick);
