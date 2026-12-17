// 通过 Edge DevTools Protocol 在真实浏览器页里模拟 Ctrl+V，回读粘贴事件看到的内容
// usage: node cdp_paste_test.mjs <port>
const port = process.argv[2] || '9333';

async function getWsUrl() {
  for (let i = 0; i < 40; ++i) {
    try {
      const r = await fetch(`http://127.0.0.1:${port}/json/list`);
      const list = await r.json();
      const page = list.find(t => t.type === 'page' && t.url.includes('editor_test.html'))
                || list.find(t => t.type === 'page');
      if (page && page.webSocketDebuggerUrl) return page.webSocketDebuggerUrl;
    } catch (e) {}
    await new Promise(r => setTimeout(r, 250));
  }
  throw new Error('no page target');
}

const wsUrl = await getWsUrl();
const ws = new WebSocket(wsUrl);
await new Promise((res, rej) => { ws.onopen = res; ws.onerror = rej; });
let nextId = 1;
const pending = new Map();
ws.onmessage = ev => {
  const m = JSON.parse(ev.data);
  if (m.id && pending.has(m.id)) {
    const { resolve, reject } = pending.get(m.id);
    pending.delete(m.id);
    m.error ? reject(new Error(JSON.stringify(m.error))) : resolve(m.result);
  }
};
function send(method, params = {}) {
  return new Promise((resolve, reject) => {
    const id = nextId++;
    pending.set(id, { resolve, reject });
    ws.send(JSON.stringify({ id, method, params }));
  });
}
async function evalJs(expr) {
  const r = await send('Runtime.evaluate', { expression: expr, returnByValue: true, awaitPromise: true });
  if (r.exceptionDetails) throw new Error(JSON.stringify(r.exceptionDetails));
  return r.result.value;
}

await send('Runtime.enable');
await send('Page.enable');
await send('Page.reload', { ignoreCache: true });
await new Promise(r => setTimeout(r, 1200));
await send('Page.bringToFront');
// 清空上一次内容并聚焦编辑区
await evalJs(`(() => {
  const ed = document.getElementById('ed');
  ed.innerHTML = ''; ed.focus();
  window.__paste = null; window.__saved = '';
  document.getElementById('log').textContent = '';
  document.getElementById('saved').textContent = '';
  const r = ed.getBoundingClientRect();
  return {x: Math.round(r.left + r.width/2), y: Math.round(r.top + r.height/2)};
})()`);

const pt = await evalJs(`(() => { const r = document.getElementById('ed').getBoundingClientRect();
  return {x: Math.round(r.left + r.width/2), y: Math.round(r.top + r.height/2)}; })()`);
await send('Input.dispatchMouseEvent', { type: 'mousePressed', x: pt.x, y: pt.y, button: 'left', clickCount: 1 });
await send('Input.dispatchMouseEvent', { type: 'mouseReleased', x: pt.x, y: pt.y, button: 'left', clickCount: 1 });
await send('Input.dispatchKeyEvent', { type: 'rawKeyDown', modifiers: 2, key: 'v', code: 'KeyV', windowsVirtualKeyCode: 86, nativeVirtualKeyCode: 86 });
await send('Input.dispatchKeyEvent', { type: 'keyUp', modifiers: 2, key: 'v', code: 'KeyV', windowsVirtualKeyCode: 86, nativeVirtualKeyCode: 86 });
await new Promise(r => setTimeout(r, 800));
await evalJs(`document.getElementById('save').click()`);
const out = await evalJs(`({
  paste: window.__paste,
  saved: window.__saved,
  editorHtmlHead: document.getElementById('ed').innerHTML.slice(0, 160)
})`);
console.log(JSON.stringify(out, null, 2));
ws.close();
