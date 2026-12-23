const $ = id => document.getElementById(id);
const REASONS = {
  open_live_counter: 'Page du compteur en direct non reconnue.',
  not_found: 'Compteur en direct reconnu, nombre illisible.',
  ambiguous: 'Plusieurs grands nombres : rien n’est envoyé.',
  opening: 'Ouverture du compteur…', no_page: 'Onglet en cours de chargement.'
};
const APP = { pending: 'En attente : choisis le compte dans SublyCount.', ignored: 'Chaîne ignorée dans SublyCount.' };
const short = id => id.slice(0, 6) + '…' + id.slice(-4);
function setLink(ui) {
  const dot = $('dot'), t = $('link'), hint = $('hint');
  dot.className = 'dot';
  if (!ui) { t.textContent = 'Démarrage…'; hint.textContent = ''; return; }
  if (ui.native === 'ok') { dot.classList.add('ok'); t.textContent = 'Connectée à SublyCount'; hint.textContent = ''; }
  else if (ui.native === 'app_offline') { dot.classList.add('warn'); t.textContent = 'SublyCount fermé'; hint.textContent = 'Ouvre le logiciel : la reconnexion est automatique.'; }
  else { dot.classList.add('bad'); t.textContent = 'Liaison locale indisponible'; hint.textContent = 'Ouvre SublyCount une fois sur ce PC (il enregistre la liaison), puis clique Reconnecter.'; }
}
function render(ui) {
  setLink(ui);
  const box = $('channels'); box.textContent = '';
  for (const c of (ui && ui.channels) || []) {
    const d = document.createElement('div'); d.className = 'ch';
    const name = document.createElement('div'); name.className = 'muted';
    name.textContent = 'Chaîne ' + short(c.channel) + (Number.isInteger(c.slot) ? ' · Compte ' + (c.slot + 1) : '');
    const n = document.createElement('b'); n.textContent = c.state === 'ok' ? Number(c.count).toLocaleString('fr-FR') : '—';
    const s = document.createElement('div'); s.className = 'muted';
    s.textContent = APP[c.app] || (c.state === 'ok' ? 'Mis à jour à ' + new Date(c.at).toLocaleTimeString('fr-FR') + (c.hidden ? ' · onglet en arrière-plan' : '') : REASONS[c.state] || '');
    const b = document.createElement('button'); b.className = 's'; b.textContent = 'Ne plus ouvrir automatiquement cette chaîne';
    b.onclick = async () => { await chrome.runtime.sendMessage({ type: 'forget', channel: c.channel }); b.textContent = 'Arrêté'; };
    d.append(name, n, s, b); box.append(d);
  }
}
chrome.storage.local.get('ui').then(x => render(x.ui));
chrome.storage.onChanged.addListener((ch, area) => { if (area === 'local' && ch.ui) render(ch.ui.newValue); });
$('retry').onclick = async () => { $('retry').textContent = 'Reconnexion…'; await chrome.runtime.sendMessage({ type: 'retry' }); $('retry').textContent = 'Reconnecter maintenant'; };

// --- Liaison manuelle 1.9 (secours) ---
const status = $('status'), key = $('key');
async function active() {
  const [tab] = await chrome.tabs.query({ active: true, currentWindow: true });
  const u = new URL(tab?.url || 'https://invalid.local');
  if (u.origin !== 'https://studio.youtube.com') throw Error('Ouvre d’abord YouTube Studio dans ce navigateur.');
  const channel = u.pathname.match(/\/channel\/(UC[A-Za-z0-9_-]{20,30})(?:\/|$)/)?.[1];
  if (!channel) throw Error('Sélectionne ta chaîne dans Studio puis réessaie.');
  return channel;
}
async function assign(slot) {
  try {
    const channel = await active(), pairKey = key.value.trim();
    if (!/^[a-f0-9]{64}$/.test(pairKey)) throw Error('Copie la clé depuis SublyCount (menu Navigateur → Liaison manuelle).');
    const { assignments = [] } = await chrome.storage.local.get('assignments');
    await chrome.storage.local.set({ pairKey, assignments: [...assignments.filter(a => a.channel !== channel && a.slot !== slot), { channel, slot }] });
    status.textContent = 'Enregistré pour le compte ' + (slot + 1) + '. Actualise l’onglet Studio si besoin.';
  } catch (e) { status.textContent = e.message; }
}
$('one').onclick = () => assign(0); $('two').onclick = () => assign(1);
chrome.storage.local.get('pairKey').then(x => key.value = x.pairKey || '');
