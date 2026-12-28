const $ = id => document.getElementById(id);
// Textes : langues.json, tiré des mêmes fichiers que le logiciel. Langue : celle choisie dans SublyCount, sinon celle du navigateur, sinon le français.
let words = {}, all = {}, code = 'fr', shown;
const t = (key, ...v) => (words[key] || key).replace(/\{(\d)\}/g, (m, i) => v[i] ?? m);
const REASONS = { open_live_counter: 'popup.notCounter', not_found: 'popup.unreadable', ambiguous: 'popup.ambiguous', opening: 'popup.opening', no_page: 'popup.loading' };
const APP = { pending: 'popup.pending', ignored: 'popup.ignored' };
const number = n => { const s = String(n); return s.length < Number(t('number.groupFrom')) ? s : s.replace(/\B(?=(\d{3})+$)/g, t('number.group')); };
function speak(lang) {
  code = all[lang] ? lang : all[chrome.i18n.getUILanguage().slice(0, 2)] ? chrome.i18n.getUILanguage().slice(0, 2) : 'fr'; words = all[code]; document.documentElement.lang = code;
  for (const e of document.querySelectorAll('[data-t]')) e.textContent = t(e.dataset.t);
  $('title').textContent = t('popup.title', chrome.runtime.getManifest().version.replace(/\.0$/, '')); $('key').placeholder = t('popup.key'); $('one').textContent = t('popup.useTab', 1); $('two').textContent = t('popup.useTab', 2); render(shown);
}
const short = id => id.slice(0, 6) + '…' + id.slice(-4);
function setLink(ui) {
  const dot = $('dot'), link = $('link'), hint = $('hint');
  dot.className = 'dot';
  if (!ui) { link.textContent = t('popup.starting'); hint.textContent = ''; return; }
  if (ui.native === 'ok') { dot.classList.add('ok'); link.textContent = t('popup.connected'); hint.textContent = ''; }
  else if (ui.native === 'app_offline') { dot.classList.add('warn'); link.textContent = t('popup.appClosed'); hint.textContent = t('popup.appClosedText'); }
  else { dot.classList.add('bad'); link.textContent = t('popup.noHost'); hint.textContent = t('popup.noHostText'); }
}
function render(ui) {
  shown = ui;
  setLink(ui);
  const box = $('channels'); box.textContent = '';
  for (const c of (ui && ui.channels) || []) {
    const d = document.createElement('div'); d.className = 'ch';
    const name = document.createElement('div'); name.className = 'muted';
    name.textContent = Number.isInteger(c.slot) ? t('popup.channelAccount', short(c.channel), c.slot + 1) : t('popup.channel', short(c.channel));
    const n = document.createElement('b'); n.textContent = c.state === 'ok' ? number(c.count) : '—';
    const s = document.createElement('div'); s.className = 'muted';
    s.textContent = APP[c.app] ? t(APP[c.app]) : c.state === 'ok' ? t(c.hidden ? 'popup.updatedBack' : 'popup.updated', new Date(c.at).toLocaleTimeString('fr-FR')) : REASONS[c.state] ? t(REASONS[c.state]) : '';
    const b = document.createElement('button'); b.className = 's'; b.textContent = t('popup.forget');
    b.onclick = async () => { await chrome.runtime.sendMessage({ type: 'forget', channel: c.channel }); b.textContent = t('popup.forgotten'); };
    d.append(name, n, s, b); box.append(d);
  }
}
Promise.all([fetch(chrome.runtime.getURL('langues.json')).then(r => r.json()), chrome.storage.local.get(['ui', 'lang'])]).then(([file, x]) => { all = file; shown = x.ui; speak(x.lang); });
chrome.storage.onChanged.addListener((ch, area) => { if (area !== 'local' || !all.fr) return; if (ch.lang) speak(ch.lang.newValue); if (ch.ui) render(ch.ui.newValue); });
$('retry').onclick = async () => { $('retry').textContent = t('popup.retrying'); await chrome.runtime.sendMessage({ type: 'retry' }); $('retry').textContent = t('popup.retry'); };

// --- Liaison manuelle 1.9 (secours) ---
const status = $('status'), key = $('key');
async function active() {
  const [tab] = await chrome.tabs.query({ active: true, currentWindow: true });
  const u = new URL(tab?.url || 'https://invalid.local');
  if (u.origin !== 'https://studio.youtube.com') throw Error(t('popup.openStudio'));
  const channel = u.pathname.match(/\/channel\/(UC[A-Za-z0-9_-]{20,30})(?:\/|$)/)?.[1];
  if (!channel) throw Error(t('popup.selectChannel'));
  return channel;
}
async function assign(slot) {
  try {
    const channel = await active(), pairKey = key.value.trim();
    if (!/^[a-f0-9]{64}$/.test(pairKey)) throw Error(t('popup.copyKey'));
    const { assignments = [] } = await chrome.storage.local.get('assignments');
    await chrome.storage.local.set({ pairKey, assignments: [...assignments.filter(a => a.channel !== channel && a.slot !== slot), { channel, slot }] });
    status.textContent = t('popup.saved', slot + 1);
  } catch (e) { status.textContent = e.message; }
}
$('one').onclick = () => assign(0); $('two').onclick = () => assign(1);
chrome.storage.local.get('pairKey').then(x => key.value = x.pairKey || '');
