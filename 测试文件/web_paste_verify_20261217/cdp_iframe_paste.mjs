// 在 iframe designMode 页面模拟 Ctrl+V 并读取 window.__events
const port = process.argv[2] || '9334';
const url = 'file:///F:/Projects/%E6%88%AA%E5%9B%BE%E5%B7%A5%E5%85%B7/%E6%B5%8B%E8%AF%95%E6%96%87%E4%BB%B6/web_paste_verify_20261217/iframe_paste_test.html';
const list = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
const br = await (await fetch(`http://127.0.0.1:${port}/json/version`)).json();
// 复用已有标签页（若已打开），否则新建
let target = list.find(t => t.type === 'page' && t.url.includes('iframe_paste_test.html'));
let ws;
if (target) {
  ws = new WebSocket(target.webSocketDebuggerUrl);
} else {
  const bw = new WebSocket(br.webSocketDebuggerUrl);
  await new Promise(r => bw.onopen = r);
  const tid = await new Promise(res => {
    bw.onmessage = ev => { const m = JSON.parse(ev.data); if (m.id === 1) res(m.result.targetId); };
    bw.send(JSON.stringify({ id: 1, method: 'Target.createTarget', params: { url } }));
  });
  const nl = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
  target = nl.find(t => t.id === tid);
  bw.close();
  await new Promise(r => setTimeout(r, 500));
  ws = new WebSocket(target.webSocketDebuggerUrl);
}
await new Promise((res, rej) => { ws.onopen = res; ws.onerror = rej; });
let id = 1; const pend = new Map();
ws.onmessage = ev => { const m = JSON.parse(ev.data); if (m.id && pend.has(m.id)) { const p = pend.get(m.id); pend.delete(m.id); m.error ? p.reject(new Error(JSON.stringify(m.error))) : p.resolve(m.result); } };
const send = (method, params = {}) => new Promise((resolve, reject) => { const i = id++; pend.set(i, { resolve, reject }); ws.send(JSON.stringify({ id: i, method, params })); });
const ev = async expr => { const r = await send('Runtime.evaluate', { expression: expr, returnByValue: true, awaitPromise: true }); if (r.exceptionDetails) throw new Error(JSON.stringify(r.exceptionDetails)); return r.result.value; };

await send('Runtime.enable'); await send('Page.enable');
await send('Page.reload', { ignoreCache: true });
await new Promise(r => setTimeout(r, 1000));
await send('Page.bringToFront');
const pt = await ev(`(() => { const r = document.getElementById('f').getBoundingClientRect(); return {x: Math.round(r.left + 120), y: Math.round(r.top + 60)}; })()`);
await send('Input.dispatchMouseEvent', { type: 'mousePressed', x: pt.x, y: pt.y, button: 'left', clickCount: 1 });
await send('Input.dispatchMouseEvent', { type: 'mouseReleased', x: pt.x, y: pt.y, button: 'left', clickCount: 1 });
await new Promise(r => setTimeout(r, 200));
await send('Input.dispatchKeyEvent', { type: 'rawKeyDown', modifiers: 2, key: 'v', code: 'KeyV', windowsVirtualKeyCode: 86, nativeVirtualKeyCode: 86 });
await send('Input.dispatchKeyEvent', { type: 'keyUp', modifiers: 2, key: 'v', code: 'KeyV', windowsVirtualKeyCode: 86, nativeVirtualKeyCode: 86 });
await new Promise(r => setTimeout(r, 700));
console.log(JSON.stringify(await ev(`({events: window.__events, inner: document.getElementById('f').contentDocument.body.innerHTML.slice(0,200)})`), null, 2));
ws.close();
