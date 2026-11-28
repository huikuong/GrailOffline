import { createServer } from 'node:http';
import { createReadStream, existsSync } from 'node:fs';
import { mkdir, readFile, stat } from 'node:fs/promises';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { randomBytes, randomInt } from 'node:crypto';
import { homedir } from 'node:os';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { attachDeckCards } from './deck.mjs';
import { anniversary } from './anniversary.js';

const simulator = fileURLToPath(new URL('.', import.meta.url));
const root = resolve(simulator, '..');
const engine = join(root, 'GrailEngine.exe');
const assetRows = (await readFile(join(root, 'card-index.tsv'), 'utf8')).trimEnd().split(/\r?\n/).slice(1);
const atlasByFilename = new Map();
const entries = [];
for (const row of assetRows) {
  const [kind, modId, code, title, file, columns, rows, tile] = row.split('\t');
  if (kind === 'role_alias' || !/^[\w.-]+\.(?:jpg|png|jpeg)$/i.test(file)) continue;
  if (!atlasByFilename.has(file)) atlasByFilename.set(file, atlasByFilename.size);
  entries.push({kind, id:Number(modId), code:Number(code), title, atlas:atlasByFilename.get(file),
    columns:Number(columns), rows:Number(rows), tile:Number(tile)});
}
attachDeckCards(entries, await readFile(join(root, 'cardDB.txt'), 'utf8'));
const playableRoles = new Set(entries.filter(card => card.kind === 'hero').map(card => card.code));
const atlases = [...atlasByFilename.keys()];
const cache = process.env.GRAIL_TTS_IMAGES || join(homedir(), 'Documents', 'My Games', 'Tabletop Simulator', 'Mods', 'Images');
let match;
let nextMatch = 0;
let lastActivity = Date.now();
const token = randomBytes(24).toString('hex');
const publicFiles = new Map([
  ['/anniversary.js', ['anniversary.js','text/javascript; charset=utf-8']],
  ['/anniversary-rules.js', ['anniversary-rules.js','text/javascript; charset=utf-8']],
  ['/', ['index.html','text/html; charset=utf-8']],
  ['/app.js', ['app.js','text/javascript; charset=utf-8']],
  ['/selection.js', ['selection.js','text/javascript; charset=utf-8']],
  ['/effects.js', ['effects.js','text/javascript; charset=utf-8']],
  ['/skills.js', ['skills.js','text/javascript; charset=utf-8']],
  ['/skill-rules.js', ['skill-rules.js','text/javascript; charset=utf-8']],
  ['/printed-skills.js', ['printed-skills.js','text/javascript; charset=utf-8']],
  ['/style.css', ['style.css','text/css; charset=utf-8']],
  ['/favicon.ico', ['art/grail.ico','image/x-icon']],
  ['/art/grail-mark.png', ['art/grail-mark.png','image/png']],
  ['/art/lobby-citadel.webp', ['art/lobby-citadel.webp','image/webp']],
  ['/art/astral-table.png', ['art/astral-table.png','image/png']],
  ['/art/arc-impact.png', ['art/arc-impact.png','image/png']],
]);
const expansionObjects=Object.values(anniversary).flatMap(row => Object.keys(row.objects));
for (const key of [...entries.filter(e => e.kind === 'hero').map(e => e.code),...expansionObjects,'legend','garden','symbols']) {
  const file = 'art/skills/' + key + '.webp';
  publicFiles.set('/' + file,[file,'image/webp']);
}
for (const name of ['cup.jpg','gem.png','crystal.png','heal.jpg','soul-yellow.jpg','soul-blue.jpg']) {
  const path = 'art/components/' + name;
  publicFiles.set('/' + path, [path, name.endsWith('.png') ? 'image/png' : 'image/jpeg']);
  const icon = path.replace(/\.[^.]+$/, '-icon.webp');
  publicFiles.set('/' + icon, [icon,'image/webp']);
}

function json(response, status, value) {
  response.writeHead(status, {'Content-Type':'application/json; charset=utf-8','Cache-Control':'no-store'});
  response.end(JSON.stringify(value));
}

async function sendFile(response, path, contentType, directive) {
  let size;
  try { size = (await stat(path)).size; }
  catch { response.writeHead(404).end(); return; }
  response.writeHead(200, {'Content-Type':contentType,'Content-Length':size, 'Cache-Control':directive,
    'Content-Security-Policy':"default-src 'self'; img-src 'self'; style-src 'self' 'unsafe-inline'; object-src 'none'; frame-ancestors 'none'",
    'Referrer-Policy':'no-referrer','X-Content-Type-Options':'nosniff'});
  const stream = createReadStream(path);
  stream.on('error', () => response.destroy());
  response.on('close', () => stream.destroy());
  stream.pipe(response);
}

async function readBody(request) {
  const chunks = [];
  let size = 0;
  for await (const chunk of request) {
    size += chunk.length;
    if (size > 1024) throw new Error('请求体过大');
    chunks.push(chunk);
  }
  return JSON.parse(Buffer.concat(chunks).toString('utf8') || '{}');
}

function setState(current, frame) {
  current.snapshot = {...frame, mode:current.mode, match:current.id, revision:++current.revision};
}

function stopMatch() {
  if (match?.process.exitCode === null) {
    match.process.stdin.end('q\n');
    const running = match.process;
    setTimeout(() => { if (running.exitCode === null) running.kill(); }, 700).unref();
  }
  match = undefined;
}

function startMatch(mode, seed = randomInt(1, 0x100000000), pool) {
  stopMatch();
  const args = ['--bridge', String(mode), String(seed)];
  if (pool) args.push('0', pool.join(','));
  const child = spawn(engine, args,
    {cwd:root, windowsHide:true, stdio:['pipe','pipe','pipe']});
  const current = {id:++nextMatch, process:child, mode, revision:0};
  match = current;
  setState(current, {type:'working'});
  let errorText = '';
  child.stderr.setEncoding('utf8').on('data', text => { errorText = (errorText + text).slice(-1600); });
  child.stdin.on('error', () => {});
  child.on('error', () => setState(current, {type:'error', message:'无法启动对局引擎。请检查 GrailEngine.exe。'}));
  const messages = createInterface({input:child.stdout, crlfDelay:Infinity});
  messages.on('line', line => {
    try {
      const frame = JSON.parse(line);
      if (['draft','decision','finished','error'].includes(frame.type)) setState(current, frame);
    } catch {
      setState(current, {type:'error',message:'引擎回传了无效的对局状态。'});
      child.kill();
    }
  });
  child.on('close', () => {
    if (!['finished','error'].includes(current.snapshot.type))
      setState(current, {type:'error', message:errorText.trim() || '对局引擎已关闭。'});
  });
  return current.snapshot;
}

const noOpen = process.argv.includes('--no-open');
let origin;
const server = createServer(async (request, response) => {
  const expectedHost = new URL(origin).host;
  if (request.headers.host !== expectedHost) return json(response, 403, {message:'本机主机名无效'});
  const path = new URL(request.url, origin).pathname;
  try {
    if (request.method === 'GET' && publicFiles.has(path)) {
      const [file, type] = publicFiles.get(path);
      return await sendFile(response, join(simulator,file), type, 'no-cache');
    }
    const atlas = /^\/atlas\/(\d+)$/.exec(path);
    if (request.method === 'GET' && atlas && atlases[Number(atlas[1])]) {
      const file = atlases[Number(atlas[1])];
      const bundled = join(simulator,'art','catalog',file);
      return await sendFile(response, existsSync(bundled) ? bundled : join(cache,file),
        /\.png$/i.test(file) ? 'image/png' : 'image/jpeg', 'private, max-age=3600');
    }
    if (!path.startsWith('/api/') || request.headers['x-grail-token'] !== token ||
        (request.method === 'POST' && request.headers.origin && request.headers.origin !== origin)) {
      return json(response, 404, {message:'请求无效'});
    }
    lastActivity = Date.now();
    if (request.method === 'GET' && path === '/api/cards') return json(response, 200, entries);
    if (request.method === 'GET' && path === '/api/state')
      return json(response, 200, match?.snapshot || {type:'idle'});
    if (request.method !== 'POST') return json(response, 404, {message:'请求无效'});
    const body = await readBody(request);
    if (path === '/api/start') {
      if (![2,3].includes(body.mode)) return json(response, 400, {message:'请选择 2v2 或 3v3'});
      const pool = body.pool;
      if (pool !== undefined) {
        if (!Array.isArray(pool) || pool.length > playableRoles.size || new Set(pool).size !== pool.length ||
            !pool.every(id => playableRoles.has(id)))
          return json(response, 400, {message:'卡池中含有无效或重复的角色'});
        if (pool.length < body.mode * 2)
          return json(response, 400, {message:`本局卡池至少需要 ${body.mode * 2} 位角色`});
      }
      const seed = noOpen && Number.isInteger(body.seed) && body.seed > 0 && body.seed <= 0xffffffff
        ? body.seed : undefined;
      return json(response, 200, startMatch(body.mode, seed, pool));
    }
    if (path === '/api/stop') {
      stopMatch();
      return json(response, 200, {type:'idle'});
    }
    if (path === '/api/act') {
      const current = match?.snapshot;
      const choices = current?.type === 'draft' ? current.roles :
        current?.type === 'decision' ? current.options : [];
      if (!choices.length || body.match !== current.match || body.revision !== current.revision) {
        return json(response, 409, {message:'这个行动已失效，请选择当前操作'});
      }
      let input;
      if (body.cards !== undefined) {
        const discard = current.discard;
        const cards = body.cards;
        if (!discard || !Array.isArray(cards) ||
            (cards.length !== discard.count && !(discard.optional && cards.length === 0)) ||
            new Set(cards).size !== cards.length || !cards.every(card => discard.cards.includes(card)))
          return json(response, 400, {message:'请按当前要求选择弃牌'});
        input = ['cards', ...cards].join(' ');
      } else {
        if (!Number.isInteger(body.index) || body.index < 0 || body.index >= choices.length)
          return json(response, 409, {message:'这个行动已失效，请选择当前操作'});
        input = String(body.index);
      }
      const { options, roles, discard, ...board } = current;
      setState(match, {...board, type:'working'});
      match.process.stdin.write(input + '\n');
      return json(response, 200, match.snapshot);
    }
    return json(response, 404, {message:'请求无效'});
  } catch {
    if (!response.headersSent) return json(response, 400, {message:'无法处理本机请求'});
    response.destroy();
  }
});

server.listen(0, '127.0.0.1', async () => {
  origin = 'http://127.0.0.1:' + server.address().port;
  const url = origin + '/#' + token;
  console.log(url);
  if (noOpen) return;
  const candidates = [process.env['ProgramFiles(x86)'],process.env.ProgramFiles,process.env.LOCALAPPDATA].filter(Boolean)
    .flatMap(directory => [join(directory,'Microsoft','Edge','Application','msedge.exe'),
      join(directory,'Google','Chrome','Application','chrome.exe')]);
  const browser = candidates.find(existsSync);
  if (browser) {
    const profile = join(root,'userdata','browser-profile');
    await mkdir(profile,{recursive:true});
    const processWindow = spawn(browser, ['--app=' + url,'--user-data-dir=' + profile,'--no-first-run'],
      {stdio:'ignore', windowsHide:false});
    processWindow.on('error', () => openDefault(url));
    processWindow.unref();
  } else openDefault(url);
});

function openDefault(url) {
  const child = spawn('explorer.exe', [url], {stdio:'ignore', windowsHide:true});
  child.on('error', () => {});
  child.unref();
}

const idleTimer = setInterval(() => {
  if (Date.now() - lastActivity > 10 * 60 * 1000) shutdown();
}, 60_000);
idleTimer.unref();

function shutdown() {
  stopMatch();
  server.close();
  server.closeAllConnections();
}
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
