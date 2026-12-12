// Main conversation and settings window.
import * as bridge from './bridge.js';
import { ChatView } from './chat.js';
import { applyTheme, buildThemeChoices } from './theme.js';
import './memory-diagram.js';

document.documentElement.dataset.view = 'main';

const $ = (id) => document.getElementById(id);

const el = {
  modelBadge: $('model-badge'),
  themeSelect: $('theme-select'),
  themePreviews: $('theme-previews'),
  overlayRingColor: $('overlay-ring-color'),
  overlayDotColor: $('overlay-dot-color'),
  overlayCaptionColor: $('overlay-caption-color'),
  saveOverlayColors: $('save-overlay-colors-button'),
  newChat: $('new-chat-button'),
  cancelVoice: $('cancel-voice-button'),
  settingsButton: $('settings-button'),
  settingsPanel: $('settings-panel'),
  banner: $('banner'),
  composer: $('composer'),
  input: $('composer-input'),
  send: $('send-button'),
  stop: $('stop-button'),
  providerSelect: $('provider-select'),
  baseUrl: $('base-url-input'),
  model: $('model-input'),
  saveProvider: $('save-provider-button'),
  resetProvider: $('reset-provider-button'),
  testLocal: $('test-local-button'),
  localStatus: $('local-status'),
  voiceBaseUrl: $('voice-base-url-input'),
  voiceModel: $('voice-model-input'),
  saveVoice: $('save-voice-button'),
  speechVoice: $('speech-voice-input'),
  speechProvider: $('speech-provider'), kokoroOptions: $('kokoro-options'), elevenOptions: $('eleven-options'),
  elevenKey: $('eleven-key'), saveElevenKey: $('save-eleven-key'), clearElevenKey: $('clear-eleven-key'),
  elevenVoice: $('eleven-voice'), elevenList: $('eleven-list'), refreshVoices: $('load-eleven-voices'),
  elevenListField: $('eleven-list-field'), elevenListStatus: $('eleven-list-status'),
  speechRate: $('speech-rate-input'),
  saveSpeech: $('save-speech-button'),
  speechLibrary: $('speech-library'),
  previewSpeech: $('preview-speech-button'),
  speechPlayback: $('speech-playback'),
  keyStatus: $('key-status'),
  apiKey: $('api-key-input'),
  saveKey: $('save-key-button'),
  clearKey: $('clear-key-button'),
  hotkey: $('hotkey-input'),
  saveHotkey: $('save-hotkey-button'),
  hotkeyStatus: $('hotkey-status'),
  clickAway: $('click-away-checkbox'),
  pinned: $('pinned-checkbox'),
  captionsFirst: $('captions-first-checkbox'),
  captureExclusions: $('capture-exclusions'),
  capturePreview: $('capture-preview-checkbox'),
  saveCapture: $('save-capture-button'),
  captureTarget: $('capture-target-select'),
  captureButton: $('capture-button'),
  captureReady: $('capture-ready'),
  removeCapture: $('remove-capture-button'),
  captureDialog: $('capture-dialog'),
  captureImage: $('capture-preview-image'),
  captureDimensions: $('capture-preview-dimensions'),
  captureDestination: $('capture-preview-destination'),
  discardCapture: $('discard-capture-button'),
  approveCapture: $('approve-capture-button'),
  overlayDemo: $('overlay-demo-button'),
  overlayIndicator: $('overlay-indicator-button'),
  overlayClear: $('overlay-clear-button'),
  overlayCaption: $('overlay-caption-input'),
  overlayCaptionButton: $('overlay-caption-button'),
  versionLine: $('version-line'),
};


const chat = new ChatView($('messages'), $('empty-hint'));

let state = null;            // the latest "app.state" payload from the host
let busy = false;            // a reply is being streamed
let activeRequest = null;
let requestCounter = 0;
let bannerTimer = 0;
let voiceProgress = '';
let lastHotkeyProblem = '';  // so the same hotkey warning is not repeated on every state update
const sentHere = new Set();  // request ids this window sent (their user text is already shown)

// ---- helpers ----

function showBanner(text, sticky = false) {
  el.banner.textContent = text;
  el.banner.hidden = false;
  clearTimeout(bannerTimer);
  if (!sticky) bannerTimer = setTimeout(() => { el.banner.hidden = true; }, 9000);
}

// Sends to the host and reports a protocol violation in the banner (it would be a UI bug).
function send(type, payload) {
  try {
    bridge.send(type, payload);
    return true;
  } catch (error) {
    showBanner(`This could not be sent: ${error.message}`);
    return false;
  }
}

function setBusy(value) {
  busy = value;
  el.send.disabled = value;
  el.send.hidden = value;
  el.stop.hidden = !value;
  el.newChat.disabled = value;
}

function nextRequestId() {
  requestCounter += 1;
  return `r_m_${Date.now().toString(36)}_${requestCounter}`;
}

function fillSelect(select, items, selectedId) {
  select.replaceChildren();
  for (const item of items) {
    const option = document.createElement('option');
    option.value = item.id;
    option.textContent = item.label;
    select.append(option);
  }
  select.value = selectedId;
}

function providerById(id) {
  return state ? state.providers.find((p) => p.id === id) : undefined;
}

// Shows one provider's stored settings in the settings form.
function showProviderInForm(provider) {
  if (el.baseUrl.value !== provider.base_url) el.apiKey.value = '';
  el.baseUrl.value = provider.base_url;
  el.model.value = provider.model;
  el.keyStatus.textContent = provider.has_key
    ? `A key is stored for ${provider.base_url}.`
    : `Enter a key for ${provider.base_url}.`;
  el.clearKey.disabled = !provider.has_key;
  const isLocal = provider.id === 'local';
  el.apiKey.disabled = isLocal;
  el.saveKey.disabled = isLocal;
  el.clearKey.disabled = isLocal || !provider.has_key;
  if (isLocal) el.keyStatus.textContent = 'Local servers use loopback and do not need an API key.';
}

function autosizeInput() {
  el.input.style.height = 'auto';
  el.input.style.height = `${Math.min(el.input.scrollHeight, 200)}px`;
}

function focusInput() {
  el.input.focus();
}

const tabs = Array.from($('settings-tabs').querySelectorAll('[role="tab"]'));
const narrowSettings = window.matchMedia('(max-width: 580px)');
function orientTabs() {
  $('settings-tabs').setAttribute('aria-orientation', narrowSettings.matches ? 'horizontal' : 'vertical');
}
orientTabs();
narrowSettings.addEventListener('change', orientTabs);

function selectSettingsTab(selected) {
  for (const tab of tabs) {
    const active = tab === selected;
    tab.setAttribute('aria-selected', String(active));
    tab.tabIndex = active ? 0 : -1;
    $(tab.getAttribute('aria-controls')).hidden = !active;
  }
  selected.focus();
}
for (const [index, tab] of tabs.entries()) {
  tab.addEventListener('click', () => selectSettingsTab(tab));
  tab.addEventListener('keydown', (event) => {
    const next = narrowSettings.matches ? 'ArrowRight' : 'ArrowDown';
    const previous = narrowSettings.matches ? 'ArrowLeft' : 'ArrowUp';
    const targets = { [next]: (index + 1) % tabs.length, [previous]: (index + tabs.length - 1) % tabs.length,
      Home: 0, End: tabs.length - 1 };
    if (!Object.hasOwn(targets, event.key)) return;
    event.preventDefault();
    selectSettingsTab(tabs[targets[event.key]]);
  });
}

function openSettings(open) {
  el.settingsPanel.hidden = !open;
  el.settingsPanel.inert = !open;
  document.querySelector('.chat').inert = open;
  el.settingsButton.setAttribute('aria-expanded', String(open));
  if (open) tabs.find((tab) => tab.tabIndex === 0).focus();
  else el.settingsButton.focus();
}

function showHotkeyState(hotkey) {
  if (document.activeElement !== el.hotkey) el.hotkey.value = hotkey.active || hotkey.requested;
  if (hotkey.status === 'active') {
    el.hotkeyStatus.textContent = `${hotkey.active} records your voice while you hold it.`;
    // A warning about the shortcut that is still on screen no longer applies.
    if (lastHotkeyProblem !== '' && el.banner.textContent === lastHotkeyProblem) el.banner.hidden = true;
    lastHotkeyProblem = '';
    return;
  }
  const working = hotkey.active ? '' : ' Voice recording has no working shortcut right now.';
  const text = (hotkey.message || 'The shortcut is not registered.') + working;
  el.hotkeyStatus.textContent = text;
  // Tell the user once, prominently, in the main window.
  if (text !== lastHotkeyProblem) {
    lastHotkeyProblem = text;
    showBanner(text, true);
  }
}

function voiceLabel(id) {
  const name = id.slice(3);
  return name[0].toUpperCase() + name.slice(1) + (id[0] === 'b' ? ' · UK' : ' · US');
}

let loadingElevenVoices = false;
const elevenAccount = { provider: 'elevenlabs', base_url: 'https://api.elevenlabs.io' };

function showSpeechOptions() {
  if (!state) return;
  const speech = state.speech;
  const cloud = el.speechProvider.value === 'elevenlabs';
  el.elevenOptions.hidden = !cloud;
  el.kokoroOptions.hidden = cloud;
  el.previewSpeech.disabled = el.speechProvider.value !== speech.provider ||
    (cloud && (!speech.has_eleven_key || el.elevenVoice.value.trim() !== speech.eleven_voice));
  if (cloud) {
    el.refreshVoices.disabled = loadingElevenVoices || !speech.has_eleven_key;
    el.clearElevenKey.disabled = !speech.has_eleven_key;
    el.saveSpeech.disabled = Boolean(speech.downloading) || !speech.has_eleven_key || !el.elevenVoice.value.trim();
    el.saveSpeech.textContent = 'Use ElevenLabs voice';
    el.speechLibrary.textContent = (speech.has_eleven_key ? 'Key saved. ' : 'Save your key to get started. ') +
      (speech.provider === 'elevenlabs' ? 'Active voice ID: ' + speech.eleven_voice : 'Kokoro is active.');
    return;
  }
  const voice = speech.voices.find((v) => v.id === el.speechVoice.value);
  const downloading = Boolean(speech.downloading);
  el.speechVoice.disabled = downloading;
  el.saveSpeech.disabled = downloading || !voice;
  el.saveSpeech.textContent = downloading ? 'Downloading…' : voice?.installed ? 'Use voice' : 'Download and use';
  el.speechLibrary.textContent = downloading ? 'Downloading ' + voiceLabel(speech.downloading) + '…'
    : 'Saved voice: ' + voiceLabel(speech.voice) + '. Heart is included. Each additional voice downloads once (510 KiB).';
}

// ---- messages from the host ----

bridge.on('app.state', (payload) => {
  const firstState = state === null;
  const previousSpeech = state?.speech;
  const previousProvider = state ? el.providerSelect.value : null;
  state = payload;
  el.cancelVoice.hidden = payload.muted && !voiceProgress;

  const theme = payload.themes.find((t) => t.id === payload.theme) || payload.themes[0];
  if ((firstState || document.documentElement.dataset.theme !== theme.id) && !applyTheme(theme)) {
    showBanner(`The theme "${theme.name}" has invalid values and was not applied.`);
    document.documentElement.dataset.theme = 'invalid';   // still reveal the page
  }
  if (firstState) {
    fillSelect(el.themeSelect, payload.themes.map((t) => ({ id: t.id, label: t.name })), theme.id);
    buildThemeChoices(el.themePreviews, payload.themes);
  }
  el.themeSelect.value = theme.id;
  $('preview-theme-name').textContent = theme.name;
  for (const input of el.themePreviews.querySelectorAll('input')) input.checked = input.value === theme.id;
  if (payload.overlay) {
    el.overlayRingColor.value = payload.overlay.ring;
    el.overlayDotColor.value = payload.overlay.dot;
    el.overlayCaptionColor.value = payload.overlay.caption;
  }
  // The state arrives for many reasons. A field the user is typing in is left alone.
  const fill = (input, value) => {
    if (document.activeElement !== input) input.value = value;
  };
  fill(el.voiceBaseUrl, payload.voice.base_url);
  fill(el.voiceModel, payload.voice.model);
  $('voice-mode-hint').textContent = payload.voice.mode === 'managed'
    ? 'Buddy is managing local Whisper. Saving an external server switches out of managed mode.'
    : 'For automatic local speech recognition, choose Set up local Whisper from the Buddy tray menu.';
  if (!previousSpeech || previousSpeech.provider !== payload.speech.provider)
    el.speechProvider.value = payload.speech.provider;
  if (!previousSpeech || previousSpeech.eleven_voice !== payload.speech.eleven_voice)
    el.elevenVoice.value = payload.speech.eleven_voice;
  const selectedVoice = previousSpeech && previousSpeech.voice === payload.speech.voice
    ? el.speechVoice.value : payload.speech.voice;
  fillSelect(el.speechVoice, payload.speech.voices.map((v) => ({
    id: v.id, label: voiceLabel(v.id) + (v.installed ? ' · Installed' : '')
  })), selectedVoice || payload.speech.voice);
  if (!previousSpeech || previousSpeech.rate !== payload.speech.rate) fill(el.speechRate, payload.speech.rate);
  showSpeechOptions();

  const active = providerById(payload.provider) || payload.providers[0];
  el.modelBadge.textContent = `${active.label} · ${active.model || 'no model'}`;
  el.modelBadge.title = el.modelBadge.textContent;

  // Keep the provider the user is looking at in the form, if it still exists.
  const shown = providerById(previousProvider) || active;
  fillSelect(el.providerSelect, payload.providers.map((p) => ({ id: p.id, label: p.label })), shown.id);
  showProviderInForm(shown);

  showHotkeyState(payload.hotkey);
  el.clickAway.checked = payload.panel.hide_on_click_away;
  el.pinned.checked = payload.panel.pinned;
  el.captionsFirst.checked = payload.panel.captions_first;
  el.captureExclusions.value = payload.capture.exclusions.join('\n');
  el.capturePreview.checked = payload.capture.send_preview;

  el.versionLine.textContent = `Buddy ${payload.app_version}`;
  setBusy(payload.busy);

  // The page is hidden until its first theme arrives, and a hidden element cannot take focus.
  // So the first focus has to happen here, after the reveal.
  if (firstState) focusInput();
});

// Voice: "listening" and "transcribing" stay on screen for as long as they are true, and go
// away when the round ends. An error stays until something else replaces it.
const lessonView = $('pointer-lesson');
const lessonButtons = Array.from(lessonView.querySelectorAll('[data-lesson]'));
for (const button of lessonButtons) {
  button.addEventListener('click', () => send('lesson.control', { action: button.dataset.lesson }));
}
bridge.on('lesson.state', ({ step, count, playing, caption }) => {
  lessonView.hidden = !count;
  $('lesson-position').textContent = 'Step ' + step + ' / ' + count;
  $('lesson-sentence').textContent = caption;
  for (const button of lessonButtons) {
    const action = button.dataset.lesson;
    button.disabled = (action === 'previous' && step <= 1) || (action === 'next' && step >= count) ||
                      (action === 'pause' && !playing);
  }
});

bridge.on('speech.cloud_voices', ({ voices, loading, error }) => {
  loadingElevenVoices = loading;
  fillSelect(el.elevenList, [{ id: '', label: 'Choose a voice' }, ...voices.map((v) => ({ id: v.id, label: v.name || v.id }))],
    el.elevenVoice.value);
  el.elevenListField.hidden = voices.length === 0;
  el.elevenListStatus.textContent = error || (loading ? 'Loading account voices…' :
    voices.length ? voices.length + ' voices available.' : 'You can paste a voice ID from ElevenLabs.');
  showSpeechOptions();
});
bridge.on('speech.playback', ({ status }) => {
  el.speechPlayback.textContent = 'Last playback: ' + status;
});
bridge.on('voice.state', (payload) => {
  if (payload.state === 'listening' || payload.state === 'listening_toggle' ||
      payload.state === 'transcribing') {
    el.cancelVoice.hidden = false;
    voiceProgress = payload.state === 'transcribing'
      ? 'Transcribing…'
      : payload.state === 'listening_toggle'
        ? 'Listening… press the shortcut again to send.'
        : 'Listening… hold the shortcut, then release to send.';
    showBanner(voiceProgress, true);
    return;
  }
  if (payload.state === 'error') {
    showBanner(payload.error || 'Voice input failed.', true);
  } else if (voiceProgress !== '' && el.banner.textContent === voiceProgress) {
    el.banner.hidden = true;
  }
  voiceProgress = '';
  el.cancelVoice.hidden = Boolean(state?.muted);
});

bridge.on('chat.history', (payload) => {
  const active = payload.active_request === null
    ? null
    : { requestId: payload.active_request, model: payload.active_model, partial: payload.partial };
  chat.showHistory(payload.messages, active);
  activeRequest = payload.active_request;
});

bridge.on('chat.started', (payload) => {
  // Spoken questions also appear in the conversation.
  if (!sentHere.has(payload.request_id)) chat.addUser(payload.text);
  sentHere.delete(payload.request_id);
  activeRequest = payload.request_id;
  setBusy(true);
  chat.startAssistant(payload.request_id, payload.model);
});

bridge.on('chat.delta', (payload) => {
  chat.appendDelta(payload.request_id, payload.text);
});

bridge.on('chat.done', (payload) => {
  const notes = [];
  if (payload.stop_reason === 'cancelled') notes.push('Stopped.');
  if (payload.stop_reason === 'length') notes.push('The reply reached the length limit and was cut off.');
  if (payload.input_tokens !== null && payload.output_tokens !== null) {
    notes.push(`${payload.input_tokens} tokens in, ${payload.output_tokens} out`);
  }
  chat.finish(payload.request_id, notes.join(' '));
  activeRequest = null;
  setBusy(false);
});

bridge.on('chat.error', (payload) => {
  // An error for a request this window did not send and never saw start is not shown here.
  const mine = sentHere.delete(payload.request_id) || payload.request_id === activeRequest;
  if (!mine) return;
  chat.fail(payload.request_id, payload.message || `The request failed (${payload.code}).`);
  if (payload.request_id === activeRequest || activeRequest === null) {
    activeRequest = null;
    setBusy(false);
  }
});

bridge.on('chat.cleared', () => {
  chat.clear();
});

bridge.on('guidance.step', ({ step_number, instruction }) => {
  showBanner('Step ' + step_number + ': ' + instruction);
});
bridge.on('guidance.done', ({ reason }) => {
  showBanner(reason === 'steps_finished' ? 'Guide finished.' : 'Guide stopped.');
});
bridge.on('guidance.error', ({ detail }) => showBanner(detail));

bridge.on('host.error', (payload) => {
  showBanner(payload.message || payload.code);
  if (payload.code === 'local_test_failed') {
    el.localStatus.textContent = payload.message || payload.code;
  }
});

bridge.on('local.test_result', (payload) => {
  el.localStatus.textContent = payload.message;
});

let capturePreviewId = '';
let approvedCaptureId = '';
function setCaptureReady(captureId) {
  approvedCaptureId = captureId;
  el.captureReady.hidden = !captureId;
}

bridge.on('capture.preview', (payload) => {
  capturePreviewId = payload.capture_id;
  el.captureImage.src = `data:${payload.media_type};base64,${payload.base64}`;
  el.captureDimensions.textContent = `Captured ${payload.width} × ${payload.height} pixels. This preview is local.`;
  el.captureDestination.textContent = payload.remote
    ? `Sending this draft will share the image with ${payload.destination}.`
    : `Sending this draft will share the image with the server on this PC at ${payload.destination}.`;
  if (!el.captureDialog.open) el.captureDialog.showModal();
});

bridge.on('capture.ready', (payload) => {
  if (payload.capture_id !== capturePreviewId) return;
  setCaptureReady(payload.capture_id);
  capturePreviewId = '';
  el.captureDialog.close();
  el.captureImage.removeAttribute('src');
});
bridge.on('capture.cleared', (payload) => {
  if (approvedCaptureId === payload.capture_id) setCaptureReady('');
  if (capturePreviewId === payload.capture_id) {
    capturePreviewId = '';
    el.captureImage.removeAttribute('src');
    if (el.captureDialog.open) el.captureDialog.close();
  }
});
bridge.on('capture.used', (payload) => {
  if (approvedCaptureId === payload.capture_id) setCaptureReady('');
});

bridge.on('ui.focus_input', () => {
  if (!el.settingsPanel.hidden) openSettings(false);
  focusInput();
});

bridge.on('ui.show_settings', () => {
  openSettings(true);
});

// ---- user actions ----

function submitMessage() {
  const text = el.input.value.trim();
  if (text.length === 0 || busy) return;
  const requestId = nextRequestId();
  sentHere.add(requestId);
  const message = { request_id: requestId, text };
  if (approvedCaptureId) message.capture_id = approvedCaptureId;
  if (!send('chat.send', message)) {
    sentHere.delete(requestId);
    return;
  }
  activeRequest = requestId;
  chat.addUser(text);
  el.input.value = '';
  autosizeInput();
  setBusy(true);
}

el.composer.addEventListener('submit', (event) => {
  event.preventDefault();
  submitMessage();
});

el.input.addEventListener('keydown', (event) => {
  // isComposing is true while an input method (for example for Japanese) is mid-word.
  if (event.key === 'Enter' && !event.shiftKey && !event.isComposing) {
    event.preventDefault();
    submitMessage();
  }
});

el.input.addEventListener('input', autosizeInput);

function cancelReply() {
  if (busy && activeRequest) send('chat.cancel', { request_id: activeRequest });
}

el.stop.addEventListener('click', cancelReply);

document.addEventListener('keydown', (event) => {
  if (event.key !== 'Escape' || event.isComposing) return;
  if (el.captureDialog.open) return;
  if (!el.settingsPanel.hidden) {
    openSettings(false);
    return;
  }
  cancelReply();
});

el.newChat.addEventListener('click', () => {
  if (!el.settingsPanel.hidden) openSettings(false);
  send('chat.clear', {});
  focusInput();
});
el.cancelVoice.addEventListener('click', () => send('voice.cancel', {}));
$('open-panel-button').addEventListener('click', () => send('window.open_panel', {}));
function insertExample(example) {
  el.input.value = el.input.value ? el.input.value + '\n' + example : example;
  autosizeInput();
  focusInput();
}
for (const button of document.querySelectorAll('[data-example]')) {
  button.addEventListener('click', () => insertExample(button.dataset.example));
}
$('pointer-starter').addEventListener('click', () =>
  insertExample('Walk me through this pointer:\n```cpp\nint score = 42;\nint* p = &score;\n*p = 64;\n```'));
$('screen-starter').addEventListener('click', () => {
  $('capture-target-select').value = 'window';
  el.captureButton.click();
});
el.themePreviews.addEventListener('change', (event) => {
  if (event.target.matches('input:checked')) send('settings.set_theme', { theme: event.target.value });
});

el.themeSelect.addEventListener('change', () => {
  send('settings.set_theme', { theme: el.themeSelect.value });
});
el.saveOverlayColors.addEventListener('click', () => {
  send('settings.set_overlay', {
    ring: el.overlayRingColor.value,
    dot: el.overlayDotColor.value,
    caption: el.overlayCaptionColor.value,
  });
});

el.settingsButton.addEventListener('click', () => {
  openSettings(el.settingsPanel.hidden);
});

el.providerSelect.addEventListener('change', () => {
  el.apiKey.value = '';
  const provider = providerById(el.providerSelect.value);
  if (provider) showProviderInForm(provider);
});

el.saveProvider.addEventListener('click', () => {
  send('settings.set_provider', {
    provider: el.providerSelect.value,
    base_url: el.baseUrl.value.trim(),
    model: el.model.value.trim(),
  });
});

el.resetProvider.addEventListener('click', () => {
  const provider = providerById(el.providerSelect.value);
  if (!provider) return;
  el.apiKey.value = '';
  el.baseUrl.value = provider.default_base_url;
  el.model.value = provider.default_model;
});

el.testLocal.addEventListener('click', () => {
  const endpoint = el.baseUrl.value.trim();
  const model = el.model.value.trim();
  if (endpoint.length > 0 && model.length > 0) send('local.test_model', { endpoint, model });
});
el.saveVoice.addEventListener('click', () => {
  const base_url = el.voiceBaseUrl.value.trim();
  const model = el.voiceModel.value.trim();
  if (base_url.length === 0 || model.length === 0) {
    showBanner('Enter both the transcription server URL and its model.');
    return;
  }
  send('settings.set_voice', { base_url, model });
});
el.speechVoice.addEventListener('change', showSpeechOptions);
el.speechProvider.addEventListener('change', showSpeechOptions);
el.elevenVoice.addEventListener('input', showSpeechOptions);
el.elevenList.addEventListener('change', () => {
  if (el.elevenList.value) el.elevenVoice.value = el.elevenList.value;
  showSpeechOptions();
});
el.saveElevenKey.addEventListener('click', () => {
  const key = el.elevenKey.value.trim();
  if (key && send('settings.set_api_key', { ...elevenAccount, key })) el.elevenKey.value = '';
});
el.clearElevenKey.addEventListener('click', () => send('settings.clear_api_key', elevenAccount));
el.refreshVoices.addEventListener('click', () => send('settings.list_eleven_voices', {}));
el.saveSpeech.addEventListener('click', () => {
  if (el.speechProvider.value === 'elevenlabs') {
    send('settings.set_eleven_voice', { voice: el.elevenVoice.value.trim() });
    return;
  }
  const rate = Math.max(-10, Math.min(10, Number.parseInt(el.speechRate.value, 10) || 0));
  send('settings.set_speech', { voice: el.speechVoice.value, rate });
});
el.previewSpeech.addEventListener('click', () => {
  if (state?.muted) {
    showBanner('Unmute Buddy to hear the voice preview.');
    return;
  }
  overlayDebug('caption', 'Rotate the cube. Its local axes turn with it.');
});

el.baseUrl.addEventListener('input', () => { el.apiKey.value = ''; });
el.saveKey.addEventListener('click', () => {
  const key = el.apiKey.value.trim();
  if (key.length === 0) return;
  if (send('settings.set_api_key', { provider: el.providerSelect.value, base_url: el.baseUrl.value.trim(), key })) {
    el.apiKey.value = '';   // the key is not kept in the page once it has been handed over
  }
});

el.clearKey.addEventListener('click', () => {
  send('settings.clear_api_key', { provider: el.providerSelect.value, base_url: el.baseUrl.value.trim() });
});

// ---- floating panel settings and controls ----

function applyHotkey() {
  const text = el.hotkey.value.trim();
  if (text.length === 0) return;
  el.hotkey.blur();   // so the field shows what the host actually registered
  send('settings.set_hotkey', { hotkey: text });
}

el.saveHotkey.addEventListener('click', applyHotkey);
el.hotkey.addEventListener('keydown', (event) => {
  if (event.key === 'Enter') {
    event.preventDefault();
    applyHotkey();
  }
});

function sendPanelOptions(pinned) {
  send('settings.set_panel', {
    hide_on_click_away: el.clickAway.checked,
    pinned,
    captions_first: el.captionsFirst.checked,
  });
}

el.clickAway.addEventListener('change', () => sendPanelOptions(el.pinned.checked));
el.pinned.addEventListener('change', () => sendPanelOptions(el.pinned.checked));
el.captionsFirst.addEventListener('change', () => sendPanelOptions(el.pinned.checked));

el.captureButton.addEventListener('click', () => {
  send('capture.request', { target: el.captureTarget.value, preview: true });
});

el.approveCapture.addEventListener('click', () => {
  if (!capturePreviewId) return;
  send('capture.resolve', { capture_id: capturePreviewId, action: 'approve' });
});

el.discardCapture.addEventListener('click', () => {
  if (capturePreviewId) send('capture.resolve', { capture_id: capturePreviewId, action: 'discard' });
  capturePreviewId = '';
  el.captureDialog.close();
  el.captureImage.removeAttribute('src');
});

el.captureDialog.addEventListener('cancel', (event) => {
  event.preventDefault();
  el.discardCapture.click();
});

el.removeCapture.addEventListener('click', () => {
  if (approvedCaptureId) send('capture.resolve', { capture_id: approvedCaptureId, action: 'discard' });
});

el.saveCapture.addEventListener('click', () => {
  const exclusions = el.captureExclusions.value
    .split(/\r?\n/)
    .map((value) => value.trim())
    .filter((value) => value.length > 0);
  if (exclusions.length > 64 || exclusions.some((value) => value.length > 128)) {
    showBanner('Capture exclusions must contain at most 64 entries of 128 characters each.');
    return;
  }
  send('settings.set_capture', {
    exclusions,
    send_preview: el.capturePreview.checked,
  });
});

function overlayDebug(action, caption = '') {
  send('overlay.debug', { action, caption });
}
el.overlayDemo.addEventListener('click', () => overlayDebug('demo'));
el.overlayIndicator.addEventListener('click', () => overlayDebug('indicator'));
el.overlayClear.addEventListener('click', () => overlayDebug('clear'));
el.overlayCaptionButton.addEventListener('click', () => overlayDebug('caption', el.overlayCaption.value));

// ---- diagnostics: script errors and CSP violations go to the host's local log ----

window.addEventListener('error', (event) => {
  bridge.logToHost('error', `script error: ${event.message} (${event.filename}:${event.lineno})`);
});
window.addEventListener('unhandledrejection', (event) => {
  bridge.logToHost('error', `unhandled rejection: ${String(event.reason)}`);
});
document.addEventListener('securitypolicyviolation', (event) => {
  bridge.logToHost('warn', `CSP blocked ${event.violatedDirective}: ${event.blockedURI}`);
});

// ---- start ----

bridge.start();
if (bridge.hasHost) {
  send('app.ready', {});
} else {
  document.documentElement.dataset.theme = 'none';   // reveal the page so the notice is readable
  showBanner('This page is the Buddy user interface. It only works inside the Buddy app.', true);
}
