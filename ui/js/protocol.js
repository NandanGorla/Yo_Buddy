// The bridge protocol, JavaScript side.
//
// Every message in both directions is { v: 1, type: "...", payload: { ... } }.
// The rules here mirror src/core/protocol.h: change the two files together.
//
// Outgoing messages are checked before they are posted, so a UI bug is caught here and not by
// a rejection from the host. Incoming messages are checked before any UI code sees them, so the
// rest of the UI can trust their shape.

export const PROTOCOL_VERSION = 1;

const MAX_CHAT_TEXT_BYTES = 200 * 1000;
const MAX_LOG_BYTES = 2000;
const MAX_BASE_URL = 2048;
const MAX_TEXT = 1024 * 1024;
const MAX_CAPTURE_BASE64 = 8 * 1024 * 1024;
const lessonFields = ['step','count','playing','caption','focus','rotatable'];
const lessonAxisFields = ['axis_selectable','selected_axis'];
const lessonAxes = ['', 'local_x','local_y','local_z','world_x','world_y','world_z'];

const ID_RE = /^[a-z0-9_-]{1,64}$/;
const MODEL_RE = /^[A-Za-z0-9._:/@-]{0,128}$/;
const API_KEY_RE = /^[\x21-\x7E]{1,512}$/;

const encoder = new TextEncoder();
const byteLength = (s) => encoder.encode(s).length;

const isObject = (v) => v !== null && typeof v === 'object' && !Array.isArray(v);
const isString = (v, max = MAX_TEXT) => typeof v === 'string' && v.length <= max;
const isId = (v) => typeof v === 'string' && ID_RE.test(v);
const isElevenVoice = (v) => typeof v === 'string' && /^[A-Za-z0-9_-]{1,128}$/.test(v);
const isBool = (v) => typeof v === 'boolean';
const isColor = (v) => typeof v === 'string' && /^#(?:[0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/.test(v);
const isCountOrNull = (v) => v === null || (Number.isSafeInteger(v) && v >= 0);

// True when `obj` has exactly these keys: nothing missing and nothing extra.
function hasExactly(obj, keys) {
  if (!isObject(obj)) return false;
  const own = Object.keys(obj);
  return own.length === keys.length && keys.every((k) => Object.prototype.hasOwnProperty.call(obj, k));
}

// ---- UI -> host ----

const OUTGOING = {
  'app.ready': (p) => hasExactly(p, []),
  'chat.send': (p) =>
    (hasExactly(p, ['request_id', 'text']) ||
      (hasExactly(p, ['request_id', 'text', 'capture_id']) && isId(p.capture_id))) &&
    isId(p.request_id) &&
    typeof p.text === 'string' &&
    p.text.length > 0 &&
    byteLength(p.text) <= MAX_CHAT_TEXT_BYTES,
  'chat.cancel': (p) => hasExactly(p, ['request_id']) && isId(p.request_id),
  'lesson.control': (p) => hasExactly(p, ['action']) &&
    ['previous','next','pause','replay','dismiss','rotate_left','rotate_right',
      'example_vector_projection','example_local_world_cube'].includes(p.action),
  'lesson.axis_select': (p) => hasExactly(p, ['axis']) && lessonAxes.includes(p.axis),
  'chat.clear': (p) => hasExactly(p, []),
  'voice.cancel': (p) => hasExactly(p, []),
  'settings.set_theme': (p) => hasExactly(p, ['theme']) && isId(p.theme),
  'settings.set_overlay': (p) =>
    hasExactly(p, ['ring', 'dot', 'caption']) &&
    isColor(p.ring) &&
    isColor(p.dot) &&
    isColor(p.caption),
  'settings.set_provider': (p) =>
    hasExactly(p, ['provider', 'base_url', 'model']) &&
    isId(p.provider) &&
    isString(p.base_url, MAX_BASE_URL) &&
    p.base_url.length > 0 &&
    typeof p.model === 'string' &&
    MODEL_RE.test(p.model),
  'settings.set_voice': (p) =>
    hasExactly(p, ['base_url', 'model']) &&
    isString(p.base_url, MAX_BASE_URL) &&
    p.base_url.length > 0 &&
    typeof p.model === 'string' &&
    MODEL_RE.test(p.model) &&
    p.model.length > 0,
  'settings.set_speech': (p) =>
    hasExactly(p, ['voice', 'rate']) && isKokoroId(p.voice) &&
    Number.isInteger(p.rate) && p.rate >= -10 && p.rate <= 10,
  'settings.set_eleven_voice': (p) => hasExactly(p, ['voice']) && isElevenVoice(p.voice),
  'settings.list_eleven_voices': (p) => hasExactly(p, []),
  'settings.set_api_key': (p) =>
    hasExactly(p, ['provider', 'base_url', 'key']) && isId(p.provider) &&
    isString(p.base_url, MAX_BASE_URL) && p.base_url.length > 0 && typeof p.key === 'string' && API_KEY_RE.test(p.key),
  'settings.clear_api_key': (p) => hasExactly(p, ['provider', 'base_url']) && isId(p.provider) &&
    isString(p.base_url, MAX_BASE_URL) && p.base_url.length > 0,
  'settings.set_hotkey': (p) => hasExactly(p, ['hotkey']) && isString(p.hotkey, 64) && p.hotkey.length > 0,
  'settings.set_panel': (p) =>
    hasExactly(p, ['hide_on_click_away', 'pinned', 'captions_first']) &&
    isBool(p.hide_on_click_away) && isBool(p.pinned) && isBool(p.captions_first),
  'settings.set_capture': (p) =>
    hasExactly(p, ['exclusions', 'send_preview']) &&
    Array.isArray(p.exclusions) &&
    p.exclusions.length <= 64 &&
    p.exclusions.every((x) => typeof x === 'string' && x.length > 0 && x.length <= 128) &&
    isBool(p.send_preview),
  'overlay.debug': (p) =>
    hasExactly(p, ['action', 'caption']) &&
    ['demo', 'clear', 'indicator', 'caption'].includes(p.action) &&
    isString(p.caption, 512),
  'window.hide': (p) => hasExactly(p, []),
  'window.open_panel': (p) => hasExactly(p, []),
  'window.open_main': (p) => hasExactly(p, ['settings']) && isBool(p.settings),
  'local.test_model': (p) =>
    hasExactly(p, ['endpoint', 'model']) &&
    isString(p.endpoint, MAX_BASE_URL) &&
    p.endpoint.length > 0 &&
    typeof p.model === 'string' &&
    MODEL_RE.test(p.model) &&
    p.model.length > 0,
  'capture.request': (p) =>
    hasExactly(p, ['target', 'preview']) &&
    (p.target === 'monitor' || p.target === 'window') &&
    isBool(p.preview),
  'capture.resolve': (p) =>
    hasExactly(p, ['capture_id', 'action']) && isId(p.capture_id) && ['approve', 'discard'].includes(p.action),
  'ui.log': (p) =>
    hasExactly(p, ['level', 'message']) &&
    ['info', 'warn', 'error'].includes(p.level) &&
    typeof p.message === 'string' &&
    byteLength(p.message) <= MAX_LOG_BYTES,
};

// Builds a message for the host. Throws when the type is unknown or the payload is malformed.
export function buildMessage(type, payload = {}) {
  const check = OUTGOING[type];
  if (!check) throw new Error(`unknown outgoing message type: ${type}`);
  if (!check(payload)) throw new Error(`invalid payload for ${type}`);
  return { v: PROTOCOL_VERSION, type, payload };
}

// ---- host -> UI ----

const isTokenMap = (v) => isObject(v) && Object.values(v).every((x) => isString(x, 256));

const isTheme = (t) =>
  hasExactly(t, ['id', 'name', 'kind', 'tokens', 'overlay']) &&
  isId(t.id) &&
  isString(t.name, 64) &&
  ['light', 'dark', 'high-contrast'].includes(t.kind) &&
  isTokenMap(t.tokens) &&
  isTokenMap(t.overlay);

const isProvider = (p) =>
  hasExactly(p, ['id', 'label', 'base_url', 'model', 'default_base_url', 'default_model', 'has_key']) &&
  isId(p.id) &&
  isString(p.label, 64) &&
  isString(p.base_url, MAX_BASE_URL) &&
  isString(p.model, 128) &&
  isString(p.default_base_url, MAX_BASE_URL) &&
  isString(p.default_model, 128) &&
  isBool(p.has_key);

const isHotkeyState = (h) =>
  hasExactly(h, ['requested', 'active', 'status', 'message']) &&
  isString(h.requested, 64) &&
  isString(h.active, 64) &&
  ['none', 'active', 'taken', 'invalid', 'failed'].includes(h.status) &&
  isString(h.message, 400);

const isPanelState = (s) =>
  hasExactly(s, ['hide_on_click_away', 'pinned', 'captions_first']) &&
  isBool(s.hide_on_click_away) && isBool(s.pinned) && isBool(s.captions_first);
const isOverlayState = (o) =>
  hasExactly(o, ['ring', 'dot', 'caption']) &&
  isColor(o.ring) &&
  isColor(o.dot) &&
  isColor(o.caption);
const isVoiceConfig = (v) =>
  hasExactly(v, ['base_url', 'model', 'mode']) && isString(v.base_url, MAX_BASE_URL) &&
  isString(v.model, 128) && ['', 'managed', 'external', 'off'].includes(v.mode);
const isKokoroId = (id) => typeof id === 'string' && /^[ab][fm]_[a-z]{2,16}$/.test(id);
const isSpeechConfig = (v) =>
  hasExactly(v, ['voice', 'rate', 'voices', 'downloading', 'provider', 'eleven_voice', 'has_eleven_key']) &&
  ['kokoro', 'elevenlabs'].includes(v.provider) && (v.eleven_voice === '' || isElevenVoice(v.eleven_voice)) &&
  isBool(v.has_eleven_key) && isKokoroId(v.voice) &&
  Number.isInteger(v.rate) && v.rate >= -10 && v.rate <= 10 &&
  (v.downloading === '' || isKokoroId(v.downloading)) &&
  Array.isArray(v.voices) && v.voices.length <= 28 &&
  v.voices.every((item) => hasExactly(item, ['id', 'installed']) && isKokoroId(item.id) && isBool(item.installed));

const isHistoryMessage = (m) =>
  hasExactly(m, ['role', 'text']) && ['user', 'assistant'].includes(m.role) && isString(m.text);

function isCanvasShape(s) {
  if (!isObject(s)) return false;
  const fields = {
    line: ['x1', 'y1', 'x2', 'y2'], arrow: ['x1', 'y1', 'x2', 'y2'], circle: ['x', 'y', 'radius'],
    label: ['x', 'y'], highlight: ['x', 'y', 'width', 'height'], backdrop: ['x', 'y', 'width', 'height'],
  };
  if (!Object.hasOwn(fields, s.type)) return false;
  const coords = fields[s.type];
  return hasExactly(s, ['type', ...coords, ...(s.type === 'label' ? ['text'] : [])]) &&
    coords.every(key => Number.isFinite(s[key])) && (s.type !== 'label' || isString(s.text, 512));
}

function isCanvasScene(p) {
  if (!hasExactly(p, ['shapes']) && !hasExactly(p, ['shapes', 'frames'])) return false;
  if (!Array.isArray(p.shapes) || p.shapes.length > 64 || !p.shapes.every(isCanvasShape)) return false;
  if (!Object.hasOwn(p, 'frames')) return true;
  if (!p.shapes.length || !Array.isArray(p.frames) || p.frames.length < 2 || p.frames.length > 9) return false;
  return p.frames.every((frame, step) => Array.isArray(frame) && frame.length === p.shapes.length &&
    frame.every((shape, index) => {
      const final = p.shapes[index];
      return isCanvasShape(shape) && shape.type === final.type &&
        (step < p.frames.length - 1 || Object.keys(final).every(key => shape[key] === final[key]));
    }));
}

const INCOMING = {
  'canvas.scene': isCanvasScene,
  'speech.cloud_voices': (p) => hasExactly(p, ['voices', 'loading', 'error']) && isBool(p.loading) &&
    isString(p.error, 512) && Array.isArray(p.voices) && p.voices.every((v) =>
      hasExactly(v, ['id', 'name']) && isElevenVoice(v.id) && isString(v.name, 128)),
  'app.state': (p) =>
    hasExactly(p, ['app_version', 'themes', 'theme', 'provider', 'providers', 'busy', 'hotkey', 'panel', 'capture', 'muted', 'voice', 'speech', 'overlay']) &&
    isHotkeyState(p.hotkey) &&
    isPanelState(p.panel) &&
    isOverlayState(p.overlay) &&
    isVoiceConfig(p.voice) &&
    isSpeechConfig(p.speech) &&
    isObject(p.capture) &&
    hasExactly(p.capture, ['exclusions', 'send_preview']) &&
    Array.isArray(p.capture.exclusions) &&
    p.capture.exclusions.length <= 64 &&
    p.capture.exclusions.every((x) => typeof x === 'string' && x.length > 0 && x.length <= 128) &&
    isBool(p.capture.send_preview) &&
    isBool(p.muted) &&
    isString(p.app_version, 32) &&
    Array.isArray(p.themes) &&
    p.themes.length > 0 &&
    p.themes.length <= 64 &&
    p.themes.every(isTheme) &&
    isId(p.theme) &&
    isId(p.provider) &&
    Array.isArray(p.providers) &&
    p.providers.length > 0 &&
    p.providers.length <= 32 &&
    p.providers.every(isProvider) &&
    isBool(p.busy),
  'guidance.step': (p) =>
    hasExactly(p, ['step_number','element_id','instruction','highlight','expect','why','element_x','element_y','element_w','element_h']) &&
    ['step_number','element_id','element_x','element_y','element_w','element_h'].every(k => Number.isInteger(p[k])) &&
    ['instruction','highlight','expect','why'].every(k => isString(p[k], 1000)),
  'guidance.done': (p) => hasExactly(p, ['reason']) && isString(p.reason, 80),
  'guidance.error': (p) => hasExactly(p, ['code','detail']) && isString(p.code, 80) && isString(p.detail, 1000),
  'lesson.state': (p) => (hasExactly(p, lessonFields) ||
    (hasExactly(p, [...lessonFields,'prepared']) && isBool(p.prepared)) ||
    hasExactly(p, [...lessonFields,...lessonAxisFields]) ||
    (hasExactly(p, [...lessonFields,'prepared',...lessonAxisFields]) && isBool(p.prepared)) ||
    (hasExactly(p, [...lessonFields,'prepared',...lessonAxisFields,'axis_locked']) &&
      isBool(p.prepared) && isBool(p.axis_locked) && (!p.axis_locked || p.axis_selectable))) &&
    (!Object.hasOwn(p, 'axis_selectable') ||
      (isBool(p.axis_selectable) && lessonAxes.includes(p.selected_axis) &&
        (p.axis_selectable ? p.prepared === true && p.rotatable === true : p.selected_axis === ''))) &&
    isBool(p.rotatable) &&
    Number.isInteger(p.count) && p.count >= 0 && p.count <= 16 &&
    Number.isInteger(p.step) && p.step >= (p.count ? 1 : 0) && p.step <= p.count &&
    isBool(p.playing) && isString(p.caption, 512) && (p.focus === null || (p.count > 0 &&
      hasExactly(p.focus, ['pointer','target','value'])) &&
      [p.focus.pointer, p.focus.target].every(name => typeof name === 'string' && /^[A-Za-z_][A-Za-z_0-9]{0,15}$/.test(name)) &&
      Number.isInteger(p.focus.value) && p.focus.value >= -2147483648 && p.focus.value <= 2147483647),
  'speech.playback': (p) => hasExactly(p, ['status']) && isString(p.status, 4000),
  'voice.state': (p) =>
    hasExactly(p, ['state', 'error']) &&
    ['idle', 'listening', 'listening_toggle', 'transcribing', 'error'].includes(p.state) &&
    isString(p.error, 4000),
  'chat.started': (p) =>
    hasExactly(p, ['request_id', 'provider', 'model', 'text']) &&
    isId(p.request_id) &&
    isId(p.provider) &&
    isString(p.model, 128) &&
    isString(p.text),
  'chat.history': (p) =>
    hasExactly(p, ['messages', 'active_request', 'active_model', 'partial']) &&
    Array.isArray(p.messages) &&
    p.messages.length <= 10000 &&
    p.messages.every(isHistoryMessage) &&
    (p.active_request === null || isId(p.active_request)) &&
    isString(p.active_model, 128) &&
    isString(p.partial),
  'ui.focus_input': (p) => hasExactly(p, []),
  'ui.show_settings': (p) => hasExactly(p, []),
  'chat.delta': (p) => hasExactly(p, ['request_id', 'text']) && isId(p.request_id) && isString(p.text),
  'chat.done': (p) =>
    hasExactly(p, ['request_id', 'stop_reason', 'input_tokens', 'output_tokens', 'expand_available']) &&
    isId(p.request_id) &&
    isString(p.stop_reason, 64) &&
    isCountOrNull(p.input_tokens) &&
    isCountOrNull(p.output_tokens) &&
    isBool(p.expand_available),
  'chat.error': (p) =>
    hasExactly(p, ['request_id', 'code', 'message']) && isId(p.request_id) && isString(p.code, 64) && isString(p.message, 4000),
  'chat.cleared': (p) => hasExactly(p, []),
  'host.error': (p) => hasExactly(p, ['code', 'message']) && isString(p.code, 64) && isString(p.message, 4000),
  'local.test_result': (p) =>
    hasExactly(p, ['model', 'vision', 'message']) &&
    isString(p.model, 128) &&
    isBool(p.vision) &&
    isString(p.message, 4000),
  'capture.preview': (p) =>
    hasExactly(p, ['capture_id', 'destination', 'remote', 'media_type', 'base64', 'width', 'height']) &&
    isId(p.capture_id) && isString(p.destination, MAX_BASE_URL + 256) && p.destination.length > 0 && isBool(p.remote) &&
    p.media_type === 'image/png' &&
    isString(p.base64, MAX_CAPTURE_BASE64) && p.base64.length > 0 &&
    Number.isInteger(p.width) && p.width > 0 && p.width <= 8192 &&
    Number.isInteger(p.height) && p.height > 0 && p.height <= 8192,
  'capture.ready': (p) => hasExactly(p, ['capture_id']) && isId(p.capture_id),
  'capture.cleared': (p) => hasExactly(p, ['capture_id']) && isId(p.capture_id),
  'capture.used': (p) => hasExactly(p, ['capture_id']) && isId(p.capture_id),
};

// Checks a message from the host. Returns { ok: true, type, payload } or { ok: false, error }.
export function validateHostMessage(message) {
  if (!hasExactly(message, ['v', 'type', 'payload'])) return { ok: false, error: 'invalid envelope' };
  if (message.v !== PROTOCOL_VERSION) return { ok: false, error: 'unsupported protocol version' };
  if (typeof message.type !== 'string') return { ok: false, error: 'invalid type' };
  const check = Object.prototype.hasOwnProperty.call(INCOMING, message.type) ? INCOMING[message.type] : null;
  if (!check) return { ok: false, error: `unknown message type: ${message.type.slice(0, 64)}` };
  if (!check(message.payload)) return { ok: false, error: `invalid payload for ${message.type}` };
  return { ok: true, type: message.type, payload: message.payload };
}
