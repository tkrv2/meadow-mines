// Page logic: drawing the board, input, timer and saved stats.
// The WebAssembly loading and calls (createEngine, run) were written with help from Claude (Anthropic).

'use strict';
const $ = id => document.getElementById(id);
const BOMB = '<svg viewBox="0 0 32 32" aria-hidden="true"><circle cx="14" cy="20" r="9.5" fill="currentColor"/><rect x="17.7" y="8.6" width="7" height="4.6" rx="1.3" transform="rotate(45 21.2 10.9)" fill="currentColor"/><path d="M24.6 8.4Q27.8 6.8 27.4 4" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/><path d="M28.6 1.2v2M31 4.6h-2M30.2 2.2l-1.4 1.4M26 2.2l1.4 1.4" stroke="currentColor" stroke-width="1.4" stroke-linecap="round"/><path d="M8.6 18.2a6 6 0 0 1 4-4" fill="none" stroke="#fff" stroke-opacity=".35" stroke-width="1.8" stroke-linecap="round"/></svg>';
const FLAG = '<svg viewBox="0 0 32 32" aria-hidden="true"><path d="M10 5v22M5.5 27h13" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" fill="none"/><path d="M11 5.5l15 6.5-15 6.5z" fill="currentColor"/></svg>';
const presets = {easy: [9, 9, 10], medium: [16, 16, 40], hard: [16, 30, 99]};
let game = null, busy = false, flagMode = false, startedAt = null, seconds = 0;
let focusIndex = 0;

function setBusy(value) {
  busy = value;
  ['new-game', 'hint', 'difficulty', 'no-guess', 'rows', 'cols', 'mines'].forEach(id => $(id).disabled = value);
  ['rows', 'cols', 'mines'].forEach(id => $(id).disabled = value || $('difficulty').value !== 'custom');
  $('board').setAttribute('aria-busy', String(value));
}
function setMessage(text, error = false) {
  $('message-text').textContent = text;
  $('message').classList.toggle('error', error);
}
let engineRun = null;
const engineReady = createEngine().then(m => { engineRun = m.cwrap('run', 'string', ['string']); });
async function callEngine(d) {
  await engineReady;
  let cmd;
  if (d.action === 'new') cmd = `NEW ${d.rows|0} ${d.cols|0} ${d.mines|0} ${d.noGuess ? 1 : 0} ${d.seed}`;
  else if (d.action === 'reveal' || d.action === 'flag') cmd = `${d.action.toUpperCase()} ${d.r|0} ${d.c|0}`;
  else cmd = d.action === 'hint' ? 'HINT' : 'STATE';
  return engineRun(cmd);
}
async function send(data) {
  if (busy) return;
  setBusy(true);
  const generating = data.action === 'reveal' && game?.status === 0;
  $('loading').hidden = !generating;
  try {
    if (data.action === 'new') data.seed = crypto.getRandomValues(new Uint32Array(1))[0];
    if (generating) await new Promise(r => setTimeout(r, 30));
    const next = JSON.parse(await callEngine(data));
    let result = null;
    if (data.action === 'new') {
      startedAt = null; seconds = 0; focusIndex = 0; $('timer').textContent = '00:00'; $('result').hidden = true;
    }
    if (game?.status === 0 && next.status > 0 && data.action === 'reveal') startedAt = Date.now();
    if (next.status >= 2 && startedAt !== null) {
      seconds = Math.floor((Date.now() - startedAt) / 1000); startedAt = null;
      if (game?.status < 2) result = recordResult(next, seconds);
    }
    game = next; render(); renderStats(); showResult(result);
  } catch (error) {
    setMessage('Something went wrong. Refresh the page.', true);
  } finally {
    $('loading').hidden = true; setBusy(false);
  }
}
function describe(value, id) {
  const position = `Row ${Math.floor(id / game.cols) + 1}, column ${id % game.cols + 1}`;
  if (value === -1) return position + ', covered';
  if (value === -2) return position + ', flagged';
  if (value === -5) return position + ', incorrect flag';
  if (value < -2) return position + ', mine';
  return position + (value === 0 ? ', clear' : `, ${value} adjacent mines`);
}
function fitBoard() {
  if (!game) return;
  const small = window.innerWidth <= 620;
  const gap = small ? 2 : 4;
  const available = $('board-shell').clientWidth - 22;
  const byWidth = Math.floor((available - gap * (game.cols - 1)) / game.cols);
  const byHeight = small ? Infinity : Math.floor((window.innerHeight - 340 - gap * (game.rows - 1)) / game.rows);
  const max = window.innerWidth >= 1600 ? 64 : 46;
  const size = Math.max(small ? 16 : 28, Math.min(max, byWidth, byHeight));
  $('board').style.setProperty('--cell', size + 'px');
  $('board').style.setProperty('--gap', gap + 'px');
}
function render() {
  const board = $('board');
  const count = game.rows * game.cols;
  if (board.children.length !== count || +board.dataset.cols !== game.cols) {
    board.replaceChildren(); board.dataset.cols = game.cols;
    board.style.setProperty('--cols', game.cols);
    board.setAttribute('aria-rowcount', game.rows);
    board.setAttribute('aria-colcount', game.cols);
    for (let id = 0; id < count; ++id) {
      const cell = document.createElement('button');
      cell.type = 'button'; cell.dataset.id = id; cell.className = 'cell';
      cell.setAttribute('role', 'gridcell');
      cell.setAttribute('aria-rowindex', Math.floor(id / game.cols) + 1);
      cell.setAttribute('aria-colindex', id % game.cols + 1);
      board.append(cell);
    }
  }
  const hints = new Set(game.hintCells), clues = new Set(game.hintClues);
  game.cells.forEach((value, id) => {
    const cell = board.children[id];
    cell.className = 'cell'; cell.dataset.value = value;
    cell.tabIndex = id === focusIndex ? 0 : -1;
    cell.textContent = '';
    if (value >= 0) {cell.classList.add('open'); if (value === 0) cell.classList.add('zero'); else cell.textContent = value;}
    if (value === -2) {cell.classList.add('flag'); cell.innerHTML = FLAG;}
    if (value === -3 || value === -4) {cell.classList.add('mine'); cell.innerHTML = BOMB;}
    if (value === -4) cell.classList.add('exploded');
    if (value === -5) {cell.classList.add('wrong'); cell.textContent = '×';}
    if (hints.has(id)) cell.classList.add(game.hintKind === 'safe' ? 'hint-safe' : 'hint-mine');
    if (clues.has(id)) cell.classList.add('clue');
    cell.setAttribute('aria-label', describe(value, id));
  });
  const progress = Math.floor(100 * game.revealed / (count - game.mines));
  $('mine-counter').textContent = String(game.mines - game.flags).padStart(3, '0');
  $('progress').replaceChildren(document.createTextNode(progress));
  const percent = document.createElement('span'); percent.textContent = '%'; $('progress').append(percent);
  $('progress-fill').style.width = progress + '%';
  const badge = $('mode-badge');
  badge.className = 'badge' + (game.status === 2 ? ' won' : game.status === 3 ? ' lost' : '');
  badge.textContent = game.status === 2 ? 'You win!' : game.status === 3 ? 'Mine hit' : game.noGuess ? 'Logic-only' : 'Classic';
  $('board-title').textContent = `${game.rows} × ${game.cols}`;
  setMessage(game.message);
  fitBoard();
}
function setFlagMode(value) {
  flagMode = value;
  $('reveal-mode').classList.toggle('selected', !value); $('flag-mode').classList.toggle('selected', value);
  $('reveal-mode').setAttribute('aria-pressed', String(!value)); $('flag-mode').setAttribute('aria-pressed', String(value));
}
function move(id, flag = flagMode) {
  if (!game || busy || game.status >= 2) return;
  focusIndex = id;
  if (!flag && game.cells[id] > 0) { chord(id); return; }
  send({action: flag ? 'flag' : 'reveal', r: Math.floor(id / game.cols), c: id % game.cols});
}
async function chord(id) {
  const g = game, r = Math.floor(id / g.cols), c = id % g.cols;
  const around = [];
  for (let dr = -1; dr <= 1; dr++) for (let dc = -1; dc <= 1; dc++) {
    const nr = r + dr, nc = c + dc;
    if ((dr || dc) && nr >= 0 && nr < g.rows && nc >= 0 && nc < g.cols) around.push(nr * g.cols + nc);
  }
  if (around.filter(i => g.cells[i] === -2).length !== g.cells[id]) return;
  for (const i of around.filter(i => g.cells[i] === -1)) {
    if (!game || game.status >= 2) break;
    await send({action: 'reveal', r: Math.floor(i / g.cols), c: i % g.cols});
  }
}
$('board').addEventListener('click', event => {
  const cell = event.target.closest('.cell'); if (cell) move(+cell.dataset.id);
});
$('board').addEventListener('contextmenu', event => {
  event.preventDefault(); const cell = event.target.closest('.cell'); if (cell) move(+cell.dataset.id, true);
});
$('board').addEventListener('keydown', event => {
  const cell = event.target.closest('.cell'); if (!cell || !game) return;
  const id = +cell.dataset.id, r = Math.floor(id / game.cols), c = id % game.cols;
  let next = id;
  if (event.key === 'ArrowLeft' && c > 0) next--;
  else if (event.key === 'ArrowRight' && c < game.cols - 1) next++;
  else if (event.key === 'ArrowUp' && r > 0) next -= game.cols;
  else if (event.key === 'ArrowDown' && r < game.rows - 1) next += game.cols;
  else if (event.key.toLowerCase() === 'f') {event.preventDefault(); move(id, true); return;}
  else if (event.key === 'Enter' || event.key === ' ') {event.preventDefault(); move(id, false); return;}
  else return;
  event.preventDefault(); focusIndex = next;
  cell.tabIndex = -1; $('board').children[next].tabIndex = 0; $('board').children[next].focus();
});
$('settings').addEventListener('submit', event => {
  event.preventDefault();
  const custom = $('difficulty').value === 'custom';
  const [rows, cols, mines] = custom ? ['rows', 'cols', 'mines'].map(id => +$(id).value) : presets[$('difficulty').value];
  const divisor = custom && $('no-guess').checked ? 5 : 3;
  const maxMines = Math.floor(rows * cols / divisor);

if (!Number.isInteger(mines) || mines < 1 || mines > maxMines) {
  setMessage(`Choose between 1 and ${maxMines} mines.`, true);
  return;
}
  setFlagMode(false);
  send({action: 'new', rows, cols, mines, noGuess: $('no-guess').checked});
});
$('difficulty').addEventListener('change', () => {
  const custom = $('difficulty').value === 'custom';
  $('custom-fields').hidden = !custom;
  ['rows', 'cols', 'mines'].forEach(id => $(id).disabled = !custom);
});
$('reveal-mode').addEventListener('click', () => setFlagMode(false));
$('flag-mode').addEventListener('click', () => setFlagMode(true));
$('hint').addEventListener('click', () => send({action: 'hint'}));
setInterval(() => {
  const elapsed = startedAt === null ? seconds : Math.floor((Date.now() - startedAt) / 1000);
  $('timer').textContent = String(Math.floor(elapsed / 60)).padStart(2, '0') + ':' + String(elapsed % 60).padStart(2, '0');
}, 250);
window.addEventListener('resize', fitBoard);
send({action: 'state'});

function updateMineLimit() {
  const rows = +$('rows').value, cols = +$('cols').value;
  const logicOnly = $('no-guess').checked;
  const maxMines = Math.min(Math.floor(rows * cols / (logicOnly ? 5 : 3)), rows * cols - 9);
  $('mines').max = String(maxMines);
  if (+$('mines').value > maxMines) $('mines').value = String(maxMines);
  const mines = +$('mines').value;
  $('rows-val').textContent = rows;
  $('cols-val').textContent = cols;
  $('mines-val').textContent = mines;
  const density = Math.round(mines / (rows * cols) * 100);
  $('mine-limit').textContent =
    `${rows} × ${cols} · ${mines} mines · ${density}% density · max ${maxMines}` +
    (logicOnly ? ' (logic-only)' : '');
}
['rows', 'cols', 'mines', 'no-guess'].forEach(id => $(id).addEventListener('input', updateMineLimit));
$('difficulty').addEventListener('change', updateMineLimit);
updateMineLimit();
$('difficulty-buttons').addEventListener('click', e => {
  const b = e.target.closest('button'); if (!b) return;
  $('difficulty').value = b.dataset.value;
  document.querySelectorAll('#difficulty-buttons button').forEach(x => x.classList.toggle('selected', x === b));
  $('difficulty').dispatchEvent(new Event('change'));
});

const STATS_KEY = 'meadowMinesStats';
function loadStats() {
  try { return JSON.parse(localStorage.getItem(STATS_KEY)) || {played: 0, won: 0, cleared: 0, best: {}}; }
  catch { return {played: 0, won: 0, cleared: 0, best: {}}; }
}
function saveStats(s) { try { localStorage.setItem(STATS_KEY, JSON.stringify(s)); } catch {} }
const fmt = s => String(Math.floor(s / 60)).padStart(2, '0') + ':' + String(s % 60).padStart(2, '0');
const sizeKey = g => `${g.rows}x${g.cols}x${g.mines}`;
function recordResult(g, secs) {
  const s = loadStats(), key = sizeKey(g), prev = s.best[key];
  let newBest = false;
  s.played++; s.cleared += g.revealed;
  if (g.status === 2) {
    s.won++;
    if (prev === undefined || secs < prev) { s.best[key] = secs; newBest = true; }
  }
  saveStats(s);
  return {won: g.status === 2, secs, best: s.best[key], newBest,
          progress: Math.floor(100 * g.revealed / (g.rows * g.cols - g.mines))};
}
function renderStats() {
  const s = loadStats(), key = game ? sizeKey(game) : '';
  const sizes = [['Easy', '9x9x10'], ['Medium', '16x16x40'], ['Hard', '16x30x99']];
  if (key && !sizes.some(x => x[1] === key)) sizes.push(['This size', key]);
  const line = (name, value) => `<div class="stat-line"><span>${name}</span><b>${value}</b></div>`;
  $('stats').innerHTML =
    `<strong>Your stats</strong>` +
    line('Played', s.played) + line('Won', s.won) + line('Squares cleared', s.cleared) +
    `<strong class="stats-sub">Best times</strong>` +
    sizes.map(([name, k]) => line(name, s.best[k] !== undefined ? fmt(s.best[k]) : '–')).join('') +
    `<button type="button" id="reset-stats" class="text-button">Reset</button>`;
  $('reset-stats').onclick = () => { saveStats({played: 0, won: 0, cleared: 0, best: {}}); renderStats(); };
}
function showResult(r) {
  if (!r) return;
  $('result-title').textContent = r.won ? 'You win!' : 'Game over';
  $('result-detail').textContent = r.won
    ? `Time ${fmt(r.secs)} · ` + (r.newBest ? 'New best time!' : `Best ${fmt(r.best)}`)
    : `You cleared ${r.progress}% in ${fmt(r.secs)}.`;
  $('result').hidden = false;
}
$('result-again').addEventListener('click', () => $('settings').requestSubmit());
renderStats();
