const $ = id => document.getElementById(id);
const REASONS = {
  open_live_counter: 'Page du compteur en direct non reconnue.',
  not_found: 'Compteur en direct reconnu, nombre illisible.',
  ambiguous: 'Plusieurs grands nombres : rien n’est envoyé.',
  no_page: 'Onglet en cours de chargement.'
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
// Chaque carte est gardée d'une mise à jour à l'autre : un nombre qui arrive pendant un clic n'annule pas le clic.
const cards = new Map();
function add(parent, tag, cls, text = '') { const e = document.createElement(tag); e.className = cls; e.textContent = text; parent.append(e); return e; }
function card(channel) {
  const box = document.createElement('div'); box.className = 'carte';
  const line = add(box, 'div', 'ligne'), title = add(line, 'span', 'compte'); add(line, 'span', 'puce', short(channel));
  const count = add(box, 'p', 'nombre'), infos = add(box, 'div', 'infos'), foot = add(box, 'div', 'ligne'), state = add(foot, 'span', 'muted'), stop = add(foot, 'button', '', 'Ne plus ouvrir');
  stop.title = 'Ne plus ouvrir automatiquement cette chaîne';
  const info = name => { const e = add(infos, 'div', 'info', name); return add(e, 'b', ''); }, day = info('Aujourd’hui'), last = info('Dernier abonné');
  stop.onclick = async () => { await chrome.runtime.sendMessage({ type: 'forget', channel }); stop.textContent = 'Arrêté'; };
  return { box, title, count, state, day, last };
}
function render(ui) {
  setLink(ui);
  $('retry').className = ui && ui.native !== 'ok' ? 'rouge' : '';
  $('version').textContent = (ui && ui.app ? 'Logiciel ' + ui.app + ' · ' : '') + 'Extension ' + chrome.runtime.getManifest().version;
  const list = (ui && ui.channels) || [], seen = new Set(list.map(c => c.channel));
  $('vide').hidden = !ui || ui.native !== 'ok' || list.length > 0;
  for (const [id, k] of cards) if (!seen.has(id)) { k.box.remove(); cards.delete(id); }
  list.forEach((c, i) => {
    let k = cards.get(c.channel); if (!k) cards.set(c.channel, k = card(c.channel));
    if ($('channels').children[i] !== k.box) $('channels').insertBefore(k.box, $('channels').children[i] || null);
    k.title.textContent = Number.isInteger(c.slot) ? 'Compte ' + (c.slot + 1) : 'Chaîne';
    k.count.textContent = c.state === 'ok' ? Number(c.count).toLocaleString('fr-FR') : '—';
    if (c.state === 'ok') add(k.count, 'small', '', 'abonnés');
    const known = c.state === 'ok' && Number.isInteger(c.day);
    k.day.textContent = !known ? '—' : (c.day > 0 ? '+' : c.day < 0 ? '−' : '') + Math.abs(c.day).toLocaleString('fr-FR');
    k.day.className = !known || !c.day ? '' : c.day > 0 ? 'plus' : 'moins';
    // Le nombre a monté après le dernier nom connu : YouTube n'a pas donné le nom de cet abonné.
    const unnamed = c.rise > c.lastAt && new Date(c.rise).toDateString() === new Date().toDateString();
    k.last.textContent = unnamed ? (c.gain > 1 ? '+' + c.gain : 'Nouveau') + ' à ' + new Date(c.rise).toLocaleTimeString('fr-FR', { hour: '2-digit', minute: '2-digit' }) : c.last || '—';
    k.last.title = unnamed ? 'YouTube n’a pas donné de nom.' + (c.last ? ' Nom d’avant : ' + c.last : '') : c.last || '';
    k.state.textContent = APP[c.app] || (c.state === 'ok' ? 'Mis à jour à ' + new Date(c.at).toLocaleTimeString('fr-FR') + (c.hidden ? ' · onglet en arrière-plan' : '') : REASONS[c.state] || '');
  });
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
    if (!/^[a-f0-9]{64}$/.test(pairKey)) throw Error('Copie la clé depuis SublyCount (Réglages, Dépannage, Copier la clé de liaison manuelle).');
    const { assignments = [] } = await chrome.storage.local.get('assignments');
    await chrome.storage.local.set({ pairKey, assignments: [...assignments.filter(a => a.channel !== channel && a.slot !== slot), { channel, slot }] });
    status.textContent = 'Enregistré pour le compte ' + (slot + 1) + '. Actualise l’onglet Studio si besoin.';
  } catch (e) { status.textContent = e.message; }
}
$('one').onclick = () => assign(0); $('two').onclick = () => assign(1);
chrome.storage.local.get('pairKey').then(x => key.value = x.pairKey || '');
