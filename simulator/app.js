import {centerOf, clearBattleEffects, playBattleEffects} from '/effects.js';
import {exclusiveCards, skillTitle, tokenNames} from '/skills.js';
import {anniversary} from '/anniversary.js';
import {ruleIdsForRole, relatedRuleIds, ruleForId, matchingCardSkills} from '/skill-rules.js';
import {exclusiveRules, cardFootnotes} from '/printed-skills.js';
import {ADVENTURERS_PARADISE, groupMoves, legalPicks, newPick, selectTarget, toggleId} from '/selection.js';

const app = document.querySelector('#app');
const cardDialog = document.querySelector('#card-dialog');
const printDialog = document.querySelector('#print-dialog');
const seatHelp = document.querySelector('#seat-help');
const leaveDialog = document.querySelector('#leave-dialog');
const poolDialog = document.querySelector('#pool-dialog');
const poolForm = document.querySelector('#pool-form');
const token = location.hash.slice(1);
const kinds = [['hero','角色牌'],['basic','基础牌'],['special','专属牌'],['expansion','破晓角色'],['component','资源指示物']];
const components = {
  cup: ['圣杯','cup.jpg','合成获得，记在己方圣杯区。'],
  gem: ['宝石','gem.png','星石的红色面。可存于团队战绩区，也可提炼到角色的个人能量区。'],
  crystal: ['水晶','crystal.png','星石的蓝色面。提炼到角色的个人能量区后，可支付需要能量的技能。'],
  heal: ['治疗','heal.jpg','角色持有的治疗点数。受到伤害时，可按规则移除治疗来抵消伤害。'],
  'soul-yellow': ['黄魂','soul-yellow.jpg','灵魂术士的黄色灵魂。灵魂震爆、灵魂镜像等技能消耗黄魂。'],
  'soul-blue': ['蓝魂','soul-blue.jpg','灵魂术士的蓝色灵魂。灵魂赐予以及灵魂链接转移伤害时会消耗蓝魂。'],
};
const elements = ['', '风', '水', '火', '地', '雷', '光', '暗'];
const properties = ['', '血', '技', '幻', '咏', '圣'];
const phases = [['start','开始阶段'],['action','行动阶段'],['end','结束阶段']];
const actions = [['all','全部'],['attack','攻击行动'],['magic','法术行动'],['special','特殊行动']];
const effects = [
  '',
  '目标下回合行动前受到 1 点法术伤害。',
  '目标下回合选择结束回合，或摸 3 张牌后继续行动。',
  '抵挡一次可由圣盾挡下的攻击或魔弹。',
  '起始 2 点法术伤害，每转移一次增加 1 点。',
  '应战时使用，抵挡允许用圣光应对的攻击或魔弹。',
  '风系攻击，基础命中伤害为 2。',
  '水系攻击，基础命中伤害为 2。',
  '火系攻击，基础命中伤害为 2。',
  '地系攻击，基础命中伤害为 2。',
  '雷系攻击，基础命中伤害为 2。',
  '暗系攻击，基础命中伤害为 2，不能用攻击牌应战。',
];
const byId = new Map();
const heroByCode = new Map();
const basicByCode = new Map();
const basicByDeckId = new Map();
const ownersByPrint = new Map();
const uniqueHands = new Map([[192,[510001,203]],[200,[510008,212]],[201,[510007,212]]]);
const isVirtualAttack = id => id >= 150 && id < 192;
const coverLabels = {18:'妖力',19:'剑魂',24:'茧',26:'充能',32:'祝福',35:'暗月',201:'王权宝珠',202:'王权宝珠',
  203:'遗迹',204:'子弹',206:'卢恩',208:'魔力瓶',213:'言灵',214:'影',216:'结界',233:'妖力'};
let cards = [];
let state = {type:'idle'};
let pendingFrame = null;
let view = 'battle';
let category = 'hero';
let pick = newPick();
let moves = new Map();
let activeMove = null;
let legal = null;
let handStarters = new Set();
let logOpen = false;
let selectedRole = null;
let playedFrom = null;
let actionCategory = 'all';
let galleryQuery = '';
let requestInFlight = false;
let refreshId = 0;
let notice = '';
let helpSeat = null;
const missingAtlases = new Set();

function html(value) {
  return String(value ?? '').replace(/[&<>"']/g, character =>
    ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'})[character]);
}

async function api(path, body) {
  let reply;
  try {
    reply = await fetch('/api/' + path, body === undefined
      ? {headers:{'X-Grail-Token':token}}
      : {method:'POST', headers:{'X-Grail-Token':token,'Content-Type':'application/json'}, body:JSON.stringify(body)});
  } catch {
    throw new Error('本地程序已关闭。请重新打开 GrailOffline.exe。');
  }
  const payload = await reply.json();
  if (!reply.ok) throw new Error(payload.message);
  return payload;
}

function art(entry, crop='full', extra='') {
  if (!entry || missingAtlases.has(entry.atlas)) return `<div class="art missing ${extra}" aria-hidden="true"></div>`;
  const [x,y,w,h] = crop === 'portrait' ? [.03,.12,.94,.53] : crop === 'detail' ? [.07,.12,.85,.43] : [0,0,1,1];
  const left = -(entry.tile % entry.columns + x) * 100 / w;
  const top = -(Math.floor(entry.tile / entry.columns) + y) * 100 / h;
  return `<div class="art ${extra}"><img alt="" loading="lazy" data-atlas="${entry.atlas}" src="/atlas/${entry.atlas}"
    style="width:${entry.columns*100/w}%;height:${entry.rows*100/h}%;left:${left}%;top:${top}%"></div>`;
}

function modeButton(mode) {
  return `<button type="button" class="mode" data-mode="${mode}">
    <strong aria-label="${mode} 对 ${mode}">${mode}<em>v</em>${mode}</strong>
    <span>${mode-1} 名电脑队友 · ${mode} 名对手</span><i aria-hidden="true">→</i></button>`;
}

function lobby() {
  return `<section class="lobby" aria-labelledby="lobby-title">
    <img class="lobby-scene" src="/art/lobby-citadel.webp" alt="" fetchpriority="high">
    <div class="lobby-main">
      <h1 id="lobby-title">星杯传说</h1>
      <p class="lobby-description">选择对战人数，再确定本局英雄卡池。</p>
      <div class="mode-grid" role="group" aria-label="对战人数">${modeButton(2)}${modeButton(3)}</div>
      ${notice ? `<p class="lobby-description retry">${html(notice)}</p>` : ''}
    </div>
  </section>`;
}

const poolGroups = {original:'原有角色', anniversary:'十周年新增'};

function openPool(mode) {
  if (requestInFlight || poolDialog.open) return;
  poolForm.dataset.matchSize = mode;
  document.querySelector('#pool-mode').textContent = mode + 'v' + mode + ' · 单机对战';
  if (!poolForm.elements.pool) {
    const heroes = [...heroByCode.values()].sort((a,b) => a.code-b.code);
    const presets = document.querySelector('#pool-presets');
    const list = document.querySelector('#pool-list');
    const preset = (key,name,count) => `<label><input type="radio" name="pool" value="${key}" ${key==='all'?'checked':''}>
      <strong>${name}</strong><small>${count}</small></label>`;
    presets.innerHTML = preset('all','全部角色',heroes.length+' 位');
    for (const [key,name] of Object.entries(poolGroups)) {
      const group = heroes.filter(hero => Boolean(anniversary[hero.code]) === (key==='anniversary'));
      presets.insertAdjacentHTML('beforeend',preset(key,name,group.length+' 位'));
      list.insertAdjacentHTML('beforeend',`<fieldset><legend><label><input type="checkbox" data-pool-group="${key}"> ${name} · 整组选取</label></legend>
        <div class="pool-heroes">${group.map(hero => `<label><input type="checkbox" name="hero" value="${hero.code}"
          data-group="${key}"><span>${html(hero.title)}</span></label>`).join('')}</div></fieldset>`);
    }
    presets.insertAdjacentHTML('beforeend',preset('custom','自定义','逐个勾选'));
  }
  updatePool();
  poolDialog.showModal();
  poolForm.querySelector('input[name="pool"]:checked').focus();
}

function poolIds() {
  const preset = poolForm.elements.pool.value;
  return [...poolForm.querySelectorAll('input[name="hero"]')]
    .filter(input => preset==='all' || preset===input.dataset.group || (preset==='custom' && input.checked))
    .map(input => Number(input.value));
}

function updatePool() {
  const count = poolIds().length;
  const minimum = Number(poolForm.dataset.matchSize) * 2;
  const custom = poolForm.elements.pool.value === 'custom';
  document.querySelector('#pool-list').hidden = !custom;
  document.querySelector('#pool-count').textContent = count < minimum
    ? `已选 ${count} 位，至少需要 ${minimum} 位` : `本局卡池 · ${count} 位`;
  document.querySelector('#pool-confirm').disabled = count < minimum;
  if (custom) {
    for (const toggle of poolForm.querySelectorAll('[data-pool-group]')) {
      const members = [...poolForm.querySelectorAll(`[data-group="${toggle.dataset.poolGroup}"]`)];
      const selected = members.filter(input => input.checked).length;
      toggle.checked = selected === members.length;
      toggle.indeterminate = selected > 0 && selected < members.length;
    }
  }
}

poolForm.addEventListener('change',({target}) => {
  if (target.dataset.poolGroup) {
    for (const input of poolForm.querySelectorAll(`[data-group="${target.dataset.poolGroup}"]`))
      input.checked = target.checked;
  }
  updatePool();
});
document.querySelector('#pool-cancel').addEventListener('click',() => poolDialog.close());
poolForm.addEventListener('submit',event => {
  event.preventDefault();
  const mode = Number(poolForm.dataset.matchSize);
  const pool = poolIds();
  if (requestInFlight || pool.length < mode*2) return;
  poolDialog.close();
  command('start',{mode,pool});
});

function currentOptions() {
  return !requestInFlight && state.type === 'decision' ? state.options : [];
}

function prepareInput() {
  moves = groupMoves(currentOptions(), actionCategory);
  handStarters = new Set(moves.get('hand')?.rows.flatMap(row => row.cards) || []);
  activeMove = moves.get(pick.key);
  legal = activeMove ? legalPicks(activeMove, pick) : null;
}

function discardStep() {
  return !requestInFlight && state.type === 'decision' ? state.discard : null;
}

function seatTitle(seat) {
  const player = state.seats?.find(item => item.seat === seat);
  return player ? (seat === 0 ? player.title + '（你）' : player.title) : '';
}

function decisionTitle() {
  if (state.discard) return '等你弃牌';
  switch (state.incoming?.kind) {
    case 'attack': return '等你应战';
    case 'missile': return '等你响应魔弹';
    case 'intercept': return '等你决定是否代为应战';
    case 'hurt': return '等你决定治疗';
    default: return state.phase === '选择行动' ? '轮到你行动' : '等你响应';
  }
}

function incomingDescription() {
  const incoming = state.incoming;
  if (!incoming) return '';
  if (incoming.kind === 'hurt') return `待结算伤害 ${incoming.amount} 点`;
  const from = seatTitle(incoming.source);
  const card = basicByCode.get(incoming.name)?.title || (incoming.kind === 'missile' ? '魔弹' : '攻击牌');
  const to = incoming.target < 0 ? '队友' : seatTitle(incoming.target);
  return `${from} 向${incoming.target === 0 ? '你' : to}打出「${card}」`;
}

function componentIcon(key) {
  return `<img class="component-icon" alt="" aria-hidden="true" src="/art/components/${key}-icon.webp">`;
}

function resourceCount(key, count) {
  const name = components[key][0];
  return `<span class="team-resource" role="img" title="${name} ${count}" aria-label="${name} ${count}">${componentIcon(key)}<b>${count}</b></span>`;
}

const symbolNames = ['回合限定','强制','恒定','持续','展示','横置','重置','攻击行动','法术行动','治疗','宝石','水晶'];
function printedText(text) {
  return html(text).replace(/\{([^}]+)\}/g, (original, name) => {
    const i = symbolNames.indexOf(name);
    if (i < 0) return original;
    const wide = name === '攻击行动' || name === '法术行动';
    return `<span role="img" aria-label="${name}" title="${name}" class="rule-symbol${wide ? ' wide' : ''}" style="--symbol-row:${i}"><span>${name}</span></span>`;
  });
}

function printActions(role) {
  return `<div class="print-links"><button type="button" data-print-sheet="${role}">技能卡原图</button>
    <button type="button" data-print-sheet="legend">图标与时点</button></div>`;
}

function skillList(ids, role) {
  return `<dl class="skill-rules">${ids.map(id => {
    const rule = ruleForId(id,role);
    const exclusive = exclusiveRules[id];
    const extra = exclusive ? `<button type="button" class="source-link" data-print-exclusive="${id}">专属牌《${html(exclusive[1])}》</button><span class="print-body">${printedText(exclusive[2])}</span>` : '';
    return `<div data-rule="${id}"><dt><strong>${printedText(rule.heading)}</strong><small>${html(rule.timing)}</small></dt>
      <dd>${rule.text ? `<span class="print-body">${printedText(rule.text)}</span>` : ''}${extra}</dd></div>`;
  }).join('')}</dl>`;
}

function printedRole(role) {
  if (anniversary[role]) {
    const extras=Object.entries(anniversary[role].objects).map(([key,name]) =>
      `<button type="button" data-anniv-sheet="${key}" data-title="${html(name)}">${html(name)}</button>`).join('');
    return `${printActions(role)}${extras ? `<div class="print-links">${extras}</div>` : ''}
      ${skillList(ruleIdsForRole(role),role)}`;
  }
  const source = role === 108 ? '<p class="print-source">節日魔導 · 10th-TC008F2</p>' : '';
  const foot = cardFootnotes[role];
  return `${printActions(role)}${source}${skillList(ruleIdsForRole(role),role)}${foot ? `<p class="print-footnote">${html(foot)}</p>` : ''}`;
}

function skillBranchLabel(id, label) {
  return (id === 2005 || id === 2025) && label ? label.replace('苍炎之魂',skillTitle(2005)) : label;
}

function skillButton(id, selected, role) {
  // These two native actions are the two alternatives on one printed skill.
  const effect = id === 1203 ? '将对方【战绩区】的1{宝石}转移到我方【战绩区】' :
    id === 1204 ? '将我方【战绩区】的{水晶}全部转换为{宝石}' : '';
  return `<button type="button" class="skill-button" data-skill="${id}" aria-pressed="${id === selected}">${html(skillTitle(id,role))}${effect ? `<small>${printedText(effect)}</small>` : ''}</button>`;
}

function renderStatus(player) {
  const statuses = player.effects.reduce((counts, code) =>
    counts.set(code, (counts.get(code) || 0) + 1),new Map());
  return `
    <span class="status heal" title="可用于抵消伤害">${componentIcon('heal')}治疗 ${player.heal}</span>
    ${[...statuses].map(([code,count]) => `<span class="status s-${code}">${html(code===22603 ? 'Tricky' : basicByCode.get(code)?.title || '基础效果')}${count > 1 ? ' ×' + count : ''}</span>`).join('')}
    ${player.exclusive.map(index => `<span class="status exclusive">${html(exclusiveCards[index]?.[2])}</span>`).join('')}
    ${(player.markers || []).map(name => `<span class="status exclusive">${html(name)}</span>`).join('')}
    ${player.tokens.map((token,index) => {
      const name = tokenNames[player.role]?.[index];
      if (index === 2 && [19,35].includes(player.role)) return '';
      const soul = player.role === 22 ? ['soul-yellow','soul-blue'][index] : null;
      return token.limit && (name || token.count)
        ? `<span class="status token t-${index}" title="角色指示物上限 ${token.limit}">${soul ? componentIcon(soul) : ''}${name || '指示物'} ${token.count}</span>` : '';
    }).join('')}
    ${player.cover || player.role === 19 ? `<span class="status" title="${html((player.publicCover || []).map(c=>battlePrint(c)?.title).join('、'))}">${coverLabels[player.role] || '盖牌'} ${player.cover}</span>` : ''}
    ${player.tapped ? '<span class="status">横置</span>' : ''}`;
}

function renderSeat(player, seatNumber) {
  const active = state.round > 0 && state.type !== 'finished' && player.seat === state.active;
  const responding = state.type === 'decision' && !requestInFlight && player.seat === 0;
  const targeted = legal?.targets.has(player.seat) || legal?.replacements.has(player.seat);
  const positions = pick.targets.flatMap((id, i) => id === player.seat ? [i + 1] : []);
  const selected = positions.length > 0;
  const repeat = selected && legal?.targets.has(player.seat);
  const choosing = Boolean(legal && (legal.targets.size || pick.targets.length));
  const entry = heroByCode.get(player.role);
  const last = player.lastPlay;
  const card = last && battlePrint(last.card);
  const timing = last?.timing === 'response' ? '应战' : '主动';
  const cardName = last && (isVirtualAttack(last.card.id) ? elements[last.card.element] + '系虚拟攻击' : card?.title || '牌 #' + last.card.id);
  return `<button type="button" class="seat ${player.team === 0 ? 'blue' : 'red'} ${active ? 'active' : ''} ${player.seat === 0 ? 'mine' : ''}
    ${targeted ? 'available' : ''} ${selected ? 'target-selected' : ''}" data-seat="${player.seat}"
    aria-describedby="seat-energy-${player.seat}${last ? ' seat-last-' + player.seat : ''}"
    ${choosing ? `aria-pressed="${selected}" aria-disabled="${!targeted && !selected}"` : ''} aria-label="${repeat ? '再次选择目标' : selected ? '取消目标' : targeted ? '选择目标' : choosing ? '不可选目标' : '查看角色'} ${html(player.title)}">
    ${art(entry,'portrait')}
    <span class="identity"><small>${seatNumber}号座 · ${player.team === 0 ? '蓝队' : '红队'} · ${player.seat === 0 ? '你' : 'AI ' + player.seat}</small>
      <strong>${html(player.title)}</strong>
      <span class="seat-energy" id="seat-energy-${player.seat}" role="group" aria-label="个人星石，宝石 ${player.gem}，水晶 ${player.crystal}">
        ${resourceCount('gem',player.gem)}${resourceCount('crystal',player.crystal)}</span>
      <span class="chips"><span>手牌 ${player.handCount}</span>${renderStatus(player)}</span></span>
    ${last ? `<span id="seat-last-${player.seat}" class="seat-last-play ${last.timing}" title="上张牌 · ${timing}打出 · ${html(cardName)}">
      ${card ? art(card,'detail') : ''}<b>${timing}</b><span>${html(cardName)}</span></span>` : ''}
    ${responding ? `<span class="active-turn response-turn">${html(decisionTitle())}</span>` :
      active ? '<span class="active-turn">当前回合</span>' : ''}
    ${selected ? `<span class="pick-mark">${positions.join('、')}</span>` : ''}
  </button><button type="button" class="seat-skill-link" data-seat-help="${player.seat}"
    aria-label="查看${html(player.title)}的技能说明" aria-haspopup="dialog" aria-controls="seat-help">技能说明</button>`;
}

function renderTeam(playerTeam) {
  const blue = playerTeam === 0;
  const team = blue ? state.blue : state.red;
  return `<div class="team-bar ${blue ? 'blue' : 'red'}"><strong>${blue ? '蓝队' : '红队'}</strong>
    <div class="team-stats"><span class="morale">士气 <b>${team.morale}</b></span>${['cup','gem','crystal'].map(key => resourceCount(key,team[key])).join('')}</div>
  </div>`;
}

function draft() {
  const candidate = state.roles[selectedRole];
  return `<section class="draft">
    <div class="draft-heading"><div><p>${state.mode}v${state.mode} · 单机对战</p><h1>选择出战角色</h1></div>
      <button type="button" class="button secondary" data-return="true">返回大厅</button></div>
    <div class="draft-board">
      <div class="draft-cards">${state.roles.map((role,index) => `
        <button type="button" class="draft-card ${index === selectedRole ? 'chosen' : ''}" data-role="${index}" aria-pressed="${index === selectedRole}">
          ${art(heroByCode.get(role.id))}
          <strong>${html(role.title)}</strong>
        </button>`).join('')}</div>
      <footer class="draft-footer">
        <span>${candidate ? '已选择 ' + html(candidate.title) : '从三位候选角色中选一位。'}</span>
        ${candidate ? '<button type="button" class="button secondary" data-role-info>查看技能</button>' : ''}
        <button type="button" class="button" data-confirm-role ${candidate && !requestInFlight ? '' : 'disabled'}>确认出战</button>
      </footer>
    </div>
  </section>`;
}

function renderTable(phase) {
  const bySeat = new Map(state.seats.map(player => [player.seat,player]));
  const seated = [bySeat.get(state.tableStart ?? 0)];
  for (let i = 1; i < state.seats.length; ++i)
    seated.push(bySeat.get(seated[i-1].next));
  const last = state.visuals.findLast(event => event.kind === 'card');
  const lastCard = last && battlePrint(last.card);
  const turn = bySeat.get(state.active);
  return `<div class="table table-${state.mode}">
      <div class="table-focus" id="table-focus">
        <p class="turn-marker">${turn && state.round > 0 && state.type !== 'finished' ? html(turn.title) + '的回合' : ''}</p>
        <div class="phase-track" aria-label="回合阶段">${phases.map(([key,title]) =>
          `<span data-phase="${key}" ${state.round > 0 && state.turnPhase === key ? 'aria-current="step"' : ''}>${title}</span>`).join('')}</div>
        <div class="scoreboard">${renderTeam(0)}${renderTeam(1)}</div>
        <div class="piles">
          <div class="pile" id="draw-pile"><i>✧</i><span>牌库</span></div>
          <div class="play-area" id="play-area"><p class="table-phase">${html(phase)}</p>
            ${lastCard ? `<button class="last-card" type="button" data-printed="${lastCard.id}" title="查看最近打出的牌">
              ${art(lastCard,'detail')}<span>${html(lastCard.title)}</span></button>` : ''}
          </div>
          <div class="pile" id="discard-pile"><i>◇</i><span>弃牌</span></div>
        </div>
      </div>
      ${seated.map((player,index) => `<div class="seat-position pos-${index}">${renderSeat(player,index+1)}</div>`).join('')}
    </div>`;
}

function battlePrint(card) {
  if (uniqueHands.has(card.id)) return byId.get(uniqueHands.get(card.id)[0]);
  return basicByDeckId.get(card.id) ?? basicByCode.get(card.name);
}

function indexPrintedOwners() {
  for (const entry of cards) {
    if (!entry.specialties?.length) continue;
    const owners = [];
    for (const hero of heroByCode.values()) {
      const skills = matchingCardSkills(hero.code,entry.specialties);
      if (skills.length) {
        const names = skills.map(id => ruleForId(id,hero.code).name).join('、');
        owners.push({hero, skills, names});
      }
    }
    owners.sort((a,b) => entry.specialties.indexOf(a.skills[0]) - entry.specialties.indexOf(b.skills[0]));
    ownersByPrint.set(entry.id,owners);
  }
}

function battleCardFace(card) {
  const entry = battlePrint(card);
  if (isVirtualAttack(card.id)) return `${entry ? art(entry,'detail') : ''}<span>${html(elements[card.element])}系虚拟攻击${card.property ? ' · '+html(properties[card.property]) : ''}</span>`;
  return `${art(entry,'detail')}<span>${html(entry?.title || '牌 #' + card.id)}</span>`;
}

function actionFilters() {
  if (state.type !== 'decision' || requestInFlight || state.turnPhase !== 'action' || state.phase !== '选择行动') return '';
  return `<div class="action-filters" aria-label="行动类型">${actions.map(([key,title]) =>
    `<button type="button" data-action-filter="${key}" aria-pressed="${key === actionCategory}">
      ${title}</button>`).join('')}</div>`;
}

function canPickCard(id) {
  const discard = discardStep();
  if (discard) return discard.cards.includes(id) &&
    (pick.cards.includes(id) || pick.cards.length < discard.count);
  if (!activeMove || activeMove.key === 'hand') return handStarters.has(id);
  return pick.cards.includes(id) || legal.cards.has(id);
}

function drawChoiceCard(card, zone, holderRole) {
  const effect = zone === 'effect';
  const order = effect ? (pick.effect === card.id ? 0 : -1) : pick.cards.indexOf(card.id);
  const available = effect ? legal?.effects.has(card.id) : canPickCard(card.id);
  const entry = battlePrint(card);
  const name = entry?.title || '牌 #' + card.id;
  const unique = uniqueHands.get(card.id);
  const owners = unique ? [{hero:heroByCode.get(unique[1]),names:name}] : ownersByPrint.get(entry?.id) || [];
  const matches = owners.some(({hero}) => hero.code === holderRole);
  const skills = owners.map(({hero,names}) => hero.title + '·' + names + (hero.code === holderRole ? '（持牌角色）' : '')).join('，');
  const element = card.id===200 ? '水／火' : card.id===201 ? '风／雷' : elements[card.element];
  const label = `${name}，${element}系${properties[card.property]}${skills ? '，独有技：' + skills : ''}，牌号 ${card.id}`;
  return `<button type="button" data-${zone}="${card.id}" class="play-card ${matches ? 'has-specialty' : ''} ${available ? 'available' : ''} ${order >= 0 ? 'card-selected' : ''}"
      aria-pressed="${order >= 0}" aria-disabled="${!available && order < 0}" aria-label="${html(label)}" ${owners.length ? `title="${html(label)}"` : ''}>
    ${art(entry,'detail')}<span class="card-heading"><span class="name">${html(name)}</span>${owners.length ? '<small class="specialty-tag">独有</small>' : ''}</span>
    <span class="trait">${element}系 · ${properties[card.property]}</span>
    ${owners.length ? `<span class="specialty-ribbon" aria-hidden="true">${owners.map(({hero,names}) =>
      `<span class="specialty-row${hero.code === holderRole ? ' matches-holder' : ''}"><small>${html(hero.title)}</small><b>${html(names)}</b></span>`).join('')}</span>` : ''}
    ${order >= 0 ? `<span class="pick-mark">${order + 1}</span>` : ''}</button>`;
}

function renderCardZone(cards, zone, name, holderRole) {
  return `<div class="card-zone"><div class="zone-title">${html(name)}<span>${cards.length}</span></div>
    <div class="hand-cards" data-zone="${zone}">${cards.length ? cards.map(card => drawChoiceCard(card,zone,holderRole)).join('') :
      '<p class="hand-empty">当前没有手牌。</p>'}</div></div>`;
}

function renderHand() {
  const holder = state.seats.find(player => player.seat === 0);
  const discard = discardStep();
  const cover = (state.coverCards || []).filter(card => discard?.cover ? discard.cards.includes(card.id) :
    (!activeMove && handStarters.has(card.id)) || activeMove?.rows.some(row => row.cards.includes(card.id)));
  const effectPlayers = state.seats.filter(player => player.effectCards?.some(card => legal?.effects.has(card.id)));
  const held = new Set([...state.hand,...(state.coverCards || [])].map(c=>c.id));
  const revealed = (state.choiceCards || []).filter(c=>!held.has(c.id) &&
    (activeMove ? activeMove.rows.some(row=>row.cards.includes(c.id)) : handStarters.has(c.id)));
  return `<div class="dock-cards">${renderCardZone(state.hand,'hand','我的手牌',holder.role)}
    ${cover.length ? renderCardZone(cover,'cover','我的盖牌') : ''}
    ${revealed.length ? renderCardZone(revealed,'choice-card','可选的牌') : ''}
    ${effectPlayers.map(player => renderCardZone(player.effectCards.filter(card => legal.effects.has(card.id)),
      'effect', player.title + '的效果牌')).join('')}</div>`;
}

function targetInstruction() {
  const step = pick.targets.length;
  if (activeMove.skill === 1102) return step ? '点选获得治疗的角色' : '点选受到伤害的角色';
  if (activeMove.skill === 3403) return step ? '点选将水晶翻为宝石的角色' : '点选失去治疗的角色';
  if (activeMove.skill === 605 && legal.orderedTargets)
    return step ? '点选获得 1 治疗的角色' : '点选获得 2 治疗的角色';
  if (activeMove.skill === 2803 && legal.orderedTargets)
    return step ? '点选第二名获得治疗的队友' : '点选第一名获得治疗的队友';
  return step ? '可继续点选亮起的角色' : '点选战场上亮起的角色';
}

function refinementHint() {
  const recipient = pick.targets[0];
  const chosen = pick.energy[0] + pick.energy[1];
  const options = activeMove.rows.filter(row => recipient === undefined || row.targets[0] === recipient);
  const limit = Math.max(...options.map(row => row.energy[0] + row.energy[1]));
  const notes = [`已选 ${chosen} / ${limit} 颗`];
  if (limit === 1) {
    const stock = state.seats[0].team === 0 ? state.blue : state.red;
    notes.push(stock.gem + stock.crystal === 1 ? '战绩区仅余 1 颗星石' : '队友能量区仅余 1 格');
  }
  if (recipient === undefined) notes.push(chosen ? '点选收取星石的队友' : '点选队友和星石');
  else if (!chosen) notes.push('点选要交给队友的星石');
  else if (chosen < limit) notes.push('可再加 1 颗或确认提炼');
  return notes.join(' · ');
}

function choiceHint() {
  if (activeMove.skill === ADVENTURERS_PARADISE) return refinementHint();
  if (legal.branch === null) return '选择本次效果';
  if (legal.effects.size && pick.effect === null) return '点选该角色面前要移除的效果牌';
  if (legal.targets.size) {
    const next = targetInstruction();
    return legal.cards.size ? next + '，也可继续选牌' : next;
  }
  if (legal.cards.size) {
    if (legal.orderedCards) return pick.cards.length ? '可再选一张同系牌加强效果' : '点选发动技能的专属手牌';
    const cover = state.coverCards?.some(card => legal.cards.has(card.id));
    return (pick.cards.length ? '可继续点选' : '点选') + (cover ? '盖牌' : '手牌');
  }
  if (legal.usesEnergy && !legal.ready) return '点选资源图标调整数量';
  return legal.ready ? '可以确认' : '';
}

function confirmBar(text, enabled, discard = false) {
  return `<div class="commit-controls"><button type="button" class="button commit" data-confirm-pick ${enabled ? '' : 'disabled'}>${html(text)}</button>
    ${discard ? (pick.cards.length ? '<button type="button" class="text-button" data-clear-pick>重选</button>' : '')
      : '<button type="button" class="text-button" data-clear-pick>取消</button>'}</div>`;
}

function renderEnergy() {
  if (!legal.usesEnergy) return '';
  return `<div class="energy-picker" aria-label="资源数量">${['gem','crystal'].map((key,i) =>
    `<div class="energy-stepper"><button type="button" data-energy="${i}" data-delta="-1" aria-label="减少${components[key][0]}" ${pick.energy[i] ? '' : 'disabled'}>−</button>
      <button type="button" data-energy="${i}" data-delta="1" aria-label="增加${components[key][0]}" title="增加${components[key][0]}" ${legal.addEnergy[i] ? '' : 'disabled'}>
      ${componentIcon(key)}<b>${pick.energy[i]}</b><span aria-hidden="true">＋</span></button></div>`).join('')}</div>`;
}

function renderActions() {
  if (state.type === 'finished') {
    const won = state.seats.find(player => player.seat === 0)?.team === state.winner;
    return `<div class="result dock-command"><div><h2 class="result-title">${state.winner === 1 ? '红队' : '蓝队'}获胜</h2>
      <span>${won ? '你赢了' : '你输了'} · 第 ${state.round} 回合</span></div>
      <button class="button" type="button" data-mode="${state.mode}">再来一局</button></div>`;
  }
  if (state.type !== 'decision' || requestInFlight) return '<div class="dock-command"><p class="hint">正在结算…</p></div>';
  const discard = discardStep();
  if (discard) return `<div class="dock-command"><div class="command-prompt" aria-live="polite"><strong>${discard.cover ? '弃置盖牌' : '弃置手牌'}</strong>
      <span>点选 ${discard.count} 张 · 已选 ${pick.cards.length} / ${discard.count}</span></div>
      ${discard.optional ? '<button type="button" class="action" data-decline-discard>不弃牌</button>' : ''}
      ${confirmBar('确认弃牌',pick.cards.length === discard.count,true)}</div>`;
  if (!activeMove) {
    const other = [...moves.values()].filter(move => !move.skill && move.key !== 'hand');
    const hasSkills = [...moves.values()].some(move => move.skill);
    return `<div class="dock-command"><div class="command-prompt"><strong>${html(decisionTitle())}</strong>
      ${state.incoming ? `<span class="incoming">${html(incomingDescription())}</span>` : ''}
      <span>${handStarters.size ? '点选一张可用手牌' : hasSkills ? '点选可发动的角色技能' : other.length ? '选择本次操作' : '当前分类没有可用操作'} </span></div>
      <div class="command-choices">${other.map(move => `<button type="button" class="action" data-move="${html(move.key)}">${html(move.title)}</button>`).join('')}</div></div>`;
  }
  const title = activeMove.skill ? skillTitle(activeMove.skill,state.seats.find(p => p.seat === 0)?.role) : activeMove.key === 'hand' ?
    (basicByCode.get(state.hand.find(card => card.id === pick.cards[0])?.name)?.title || '出牌') : activeMove.title;
  const selectedSeats = pick.targets.map(seatTitle).join(' → ');
  const amount = pick.energy[0] + pick.energy[1];
  const confirmText = activeMove.skill === ADVENTURERS_PARADISE ? (amount ? `提炼 ${amount} 颗` : '确认提炼') :
    activeMove.skill ? '发动技能' : '确认' + (activeMove.key === 'hand' ? (legal.branch || '出牌') : activeMove.title);
  const handCard = activeMove.key === 'hand' && state.hand.find(card => card.id === pick.cards[0]);
  const detail = handCard ? effects[handCard.name] : legal.branches.length === 1 ? skillBranchLabel(activeMove.skill,legal.branch) : '';
  const branchButtons = legal.branches.length > 1 ? `<div class="command-choices" aria-label="效果分支">${legal.branches.map((label,i) =>
    `<button type="button" class="action" data-branch="${i}" aria-pressed="${legal.branch === label}">${html(skillBranchLabel(activeMove.skill,label) || '基础效果')}</button>`).join('')}</div>` : '';
  return `<div class="dock-command"><div class="command-prompt" aria-live="polite"><strong>${html(title)}</strong>
      ${state.incoming ? `<span class="incoming">${html(incomingDescription())}</span>` : ''}
      <span>${html(choiceHint())}</span>${selectedSeats ? `<small>目标 · ${html(selectedSeats)}</small>` : ''}
      ${detail ? `<small class="action-detail">${html(detail)}</small>` : ''}</div>
    ${branchButtons}${renderEnergy()}${confirmBar(confirmText,Boolean(legal.ready))}</div>`;
}

function renderSkills() {
  const hero = state.seats.find(player => player.seat === 0);
  const available = [...moves.values()].filter(move => move.skill);
  const ownExclusive = exclusiveCards.filter(([role]) => role === hero.role);
  const attached = hero.exclusive.map(index => exclusiveCards[index]).filter(Boolean);
  const held = [...new Map([...ownExclusive,...attached].map(card => [card[1],card])).values()];
  const id = activeMove?.skill;
  return `<div class="dock-hero"><div class="hero-heading">
      <strong>${html(hero.title)}</strong><div class="chips hero-status">${resourceCount('gem',hero.gem)}${resourceCount('crystal',hero.crystal)}${renderStatus(hero)}</div></div>
    <div class="hero-controls">${available.map(move => skillButton(move.skill,id,hero.role)).join('')}
      <button type="button" class="text-button" data-seat-help="0" aria-haspopup="dialog" aria-controls="seat-help">技能说明</button>
      <button type="button" class="text-button" data-seat-info="0">角色卡</button>${exclusiveList(held,attached)}</div>
    ${id ? `<div class="inline-skill">${skillList(relatedRuleIds(id),hero.role)}</div>` : ''}</div>`;
}

function renderDock() {
  return `<section class="hand battle-dock" aria-label="手牌与对战操作">
    ${renderActions()}${notice ? `<p class="hint" role="alert">${html(notice)}</p>` : ''}
    <div class="dock-tools">${renderSkills()}<div class="dock-navigation">${actionFilters()}
      <button type="button" class="text-button log-toggle" data-log aria-expanded="${logOpen}" aria-controls="battle-log">对局记录 ${logOpen ? '▴' : '▾'}</button></div></div>
    ${renderHand()}
    <div id="battle-log" ${logOpen ? '' : 'hidden'}><ol class="event-list">${state.log.slice(-32).reverse().map(event => `<li>${html(event)}</li>`).join('')}</ol></div></section>`;
}

const ratingMetrics = [
  ['damage','对敌伤害'],['created','创造星石'],['refined','提炼星石'],['cups','获得圣杯'],['score','总分'],
];

function matchRatings() {
  const seats = new Map(state.seats.map(player => [player.seat,player]));
  const rows = [...state.ratings].sort((a,b) => b.score - a.score || a.seat - b.seat);
  const leaders = ratingMetrics.map(([key]) => Math.max(...rows.map(row => row[key])));
  const mvps = rows.filter(row => row.mvp).map(row => seats.get(row.seat));
  const named = p => html(p.title) + '（' + html(p.playerName) + '）';
  const team = p => p.team === 0 ? '蓝队' : '红队';
  return `<section class="match-ratings result" aria-label="全员评分">
    <div class="ratings-mast">
      <div class="mvp-portraits">${mvps.map(p => art(heroByCode.get(p.role),'portrait')).join('')}</div>
      <div class="mvp-titles"><span>${mvps.length > 1 ? '并列 MVP' : '本局 MVP'}</span>
        <h2>${mvps.map(named).join('、')}</h2>
        <p class="result-title">${state.winner === 1 ? '红队' : '蓝队'}获胜</p></div>
      <button class="button" type="button" data-mode="${state.mode}">再来一局</button>
    </div>
    <h3>全员评分</h3>
    <div class="ratings-scroll"><table class="ratings-table"><thead><tr><th scope="col">角色 / 玩家</th>
      ${ratingMetrics.map(([,title]) => `<th scope="col">${title}</th>`).join('')}</tr></thead><tbody>
      ${rows.map(row => {
        const player = seats.get(row.seat);
        return `<tr data-rating-seat="${row.seat}"><th scope="row"><span class="rating-team ${player.team ? 'red' : 'blue'}">${team(player)}</span>
          ${named(player)}</th>${ratingMetrics.map(([key,title],i) => {
            const best = row[key] === leaders[i];
            const mark = !best ? '' : row[key] ? 'metric-best' : 'metric-best zero-tie';
            return `<td data-metric="${key}" class="${mark}" ${best ? 'aria-label="' + title + ' ' + row[key] + (row[key] ? '，全场最高' : '，全员并列') + '"' : ''}>${row[key]}</td>`;
          }).join('')}</tr>`;
      }).join('')}</tbody></table></div>
    <p class="ratings-rule">对敌实际伤害每点 1 分，创造、提炼星石每颗各 1 分，获得圣杯每座 3 分。金色标出各项最高贡献，总分相同可并列 MVP。</p>
  </section>`;
}

function arena() {
  if (!state.seats) return '<p class="loading">正在安排角色和座次…</p>';
  prepareInput();
  const screen = state.type === 'playback' ? 'playback' : requestInFlight ? 'working' : state.type;
  const phase = screen === 'finished' ? '对局结束' : screen === 'decision' ? decisionTitle() : '结算中';
  return `<section class="arena" data-revision="${state.revision}" data-state="${screen}"><div class="arena-toolbar">
    <div class="arena-title"><h1>${state.mode}v${state.mode} 对战</h1><span class="round">${state.round ? '第 ' + state.round + ' 回合' : '起始发牌'}</span></div>
    <div class="arena-controls"><button class="text-button skip-effects" type="button" data-skip-effects>跳过动画</button>
      <button class="button secondary" type="button" data-return="true">${state.type === 'finished' ? '返回大厅' : '结束对战'}</button></div></div>
    ${state.type === 'finished' && state.ratings?.length ? `${matchRatings()}
      <details class="result-detail"><summary>终局战场</summary>${renderTable(phase)}</details>
      <details class="result-detail"><summary>对局记录</summary><ol class="event-list">${[...state.log].reverse().map(line => '<li>'+html(line)+'</li>').join('')}</ol></details>` :
      renderTable(phase) + renderDock()}
  </section>`;
}

function gallery() {
  return `<section class="gallery"><h1>卡牌图鉴</h1>
    <div class="gallery-tools">
      <div class="filters">${kinds.map(([key,label]) => `<button type="button" class="filter ${key===category ? 'active' : ''}"
        data-category="${key}" aria-pressed="${key===category}">${label}</button>`).join('')}</div>
      <input id="gallery-search" class="search" aria-label="搜索卡名" placeholder="搜索卡名" value="${html(galleryQuery)}">
    </div><div id="gallery-results"></div>
  </section>`;
}

function drawGallery() {
  const container = document.querySelector('#gallery-results');
  if (!container) return;
  if (category === 'component') {
    const shown = Object.entries(components).filter(([, [title]]) => title.includes(galleryQuery.trim()));
    container.innerHTML = `<div class="gallery-count">${shown.length} 种</div><div class="catalog-grid">${shown.map(([key,[title,file]]) =>
      `<button type="button" class="catalog-item component-card" data-component="${key}"><img src="/art/components/${file}" alt=""><span>${title}</span></button>`).join('')}</div>`;
    return;
  }
  const displayed = cards.filter(entry => entry.kind === category && entry.title.includes(galleryQuery.trim()));
  container.innerHTML = `<div class="gallery-count">${displayed.length} 张</div><div class="catalog-grid">
    ${displayed.map(entry => `<button type="button" class="catalog-item" data-printed="${entry.id}">
      ${art(entry)}<span>${html(entry.title)}${entry.kind==='basic'?` · ${entry.id}`:''}</span></button>`).join('')}
    </div>`;
}

function setView(tab) {
  if (seatHelp.matches(':popover-open')) seatHelp.hidePopover();
  view = tab;
  if (tab !== 'battle') finishPlayback();
  render();
}

function render() {
  const focused = app.contains(document.activeElement) ? document.activeElement : null;
  const focusAttributes = focused ? [...focused.attributes].filter(attribute => attribute.name.startsWith('data-')) : [];
  const zoneScroll = [...app.querySelectorAll('[data-zone]')].map(zone => [zone.dataset.zone,zone.scrollLeft]);
  document.querySelector('#battle-tab').classList.toggle('selected',view === 'battle');
  document.querySelector('#gallery-tab').classList.toggle('selected',view === 'gallery');
  if (view === 'gallery') {
    app.innerHTML = gallery();
    drawGallery();
    return;
  }
  switch (state.type) {
    case 'idle':
      app.innerHTML = lobby();
      break;
    case 'error':
      app.innerHTML = `<section class="error-screen"><h1>本局已停止</h1><p>${html(state.message)}</p>
        <button class="button" type="button" data-return="true">返回大厅</button></section>`;
      break;
    case 'draft':
      app.innerHTML = draft();
      break;
    default:
      app.innerHTML = arena();
  }
  for (const [zone, left] of zoneScroll) {
    const strip = app.querySelector(`[data-zone="${zone}"]`);
    if (strip) strip.scrollLeft = left;
  }
  if (focusAttributes.length) {
    const selector = focusAttributes.map(attr => `[${attr.name}="${CSS.escape(attr.value)}"]`).join('');
    app.querySelector(selector)?.focus({preventScroll:true});
  }
}

function finishPlayback() {
  if (!pendingFrame) return;
  clearBattleEffects();
  state = pendingFrame;
  pendingFrame = null;
  if (view === 'battle') render();
}

function update(next) {
  const received = pendingFrame || state;
  const sameMatch = next.match === received.match;
  if (sameMatch && next.revision !== undefined && next.revision <= received.revision) return;
  const lastShown = sameMatch ? state.visuals?.at(-1)?.id || 0 : 0;
  if (pendingFrame) { clearBattleEffects(); pendingFrame = null; }
  if (!sameMatch) {
    logOpen = false;
    if (seatHelp.matches(':popover-open')) seatHelp.hidePopover();
  }
  if (!sameMatch || next.revision !== received.revision || next.type !== received.type) {
    pick = newPick();
    selectedRole = null;
    actionCategory = 'all';
  }
  const events = next.visuals?.filter(event => event.id > lastShown) || [];
  if (view !== 'battle' || !['decision','finished'].includes(next.type) ||
      !events.length || events.some(event => !event.board)) {
    state = next;
    if (view === 'battle') render();
    return;
  }
  pendingFrame = next;
  const shown = next.visuals.filter(event => event.id <= lastShown);
  playBattleEffects(events, {
    card:battleCardFace, title:seatTitle, icon:componentIcon, skill:(id,seat) => skillTitle(id,state.seats.find(p => p.seat === seat)?.role),
    role:seat => art(heroByCode.get(state.seats.find(item => item.seat === seat)?.role),'portrait'),
  }, playedFrom, event => {
    shown.push(event);
    const logCount = Math.max(0,next.log.length - (next.logSequence - event.logSequence));
    state = {...event.board, type:'playback', match:next.match, mode:next.mode, revision:next.revision,
      visuals:shown, log:next.log.slice(0,logCount)};
    render();
  }, () => {
    if (pendingFrame === next) finishPlayback();
  });
}

async function pollUntilDecision(id) {
  for (let i = 0; i < 100; ++i) {
    if (id !== refreshId) return;
    const next = await api('state');
    if (id !== refreshId) return;
    if (next.type !== 'working') {
      update(next);
      return;
    }
    await new Promise(resolve => setTimeout(resolve,120));
  }
  throw new Error('本局长时间没有响应，可返回大厅重开。');
}

async function command(path, body) {
  if (requestInFlight || (path === 'act' && !['draft','decision'].includes(state.type))) return;
  requestInFlight = true;
  const id = ++refreshId;
  notice = '';
  if (path === 'stop') finishPlayback();
  if (path === 'start') update({type:'working',mode:body.mode});
  else if (view === 'battle') render();
  try {
    const next = await api(path,body);
    update(next);
    if (next.type === 'working') await pollUntilDecision(id);
  } catch (error) {
    if (path === 'start' || state.type === 'working') update({type:'error',message:error.message});
    else { notice = error.message; update(await api('state').catch(() => ({type:'error',message:error.message}))); }
  } finally {
    requestInFlight = false;
    playedFrom = null;
    if (view === 'battle' && !pendingFrame) render();
  }
}

function submit(index) {
  const option = currentOptions()[index];
  if (state.type === 'draft' ? !state.roles[index] : !option) return;
  const card = option?.cards?.find(id => state.hand.some(item => item.id === id));
  if (card !== undefined) playedFrom = {
    card, point:centerOf(app.querySelector(`[data-hand="${card}"]`)),
  };
  command('act',{index,match:state.match,revision:state.revision});
}

function selectMove(key) {
  const move = moves.get(key);
  if (!move) return;
  if (pick.key === key) { pick = newPick(); render(); return; }
  pick = newPick(key);
  const possible = legalPicks(move,pick);
  if (!move.skill && move.rows.length === 1 && possible.ready && !possible.usesEnergy) {
    submit(possible.ready.index);
    return;
  }
  render();
}

function selectCard(id) {
  if (!canPickCard(id)) return;
  if (discardStep()) pick.cards = toggleId(pick.cards,id,false);
  else if (!activeMove || activeMove.key === 'hand') {
    if (pick.cards.includes(id)) pick = newPick();
    else { pick = newPick('hand'); pick.cards = [id]; }
  } else {
    if (pick.cards.includes(id)) { pick.targets = []; pick.effect = null; }
    pick.cards = toggleId(pick.cards,id,legal.orderedCards);
  }
  render();
}

function sendDiscard(cards) {
  const step = discardStep();
  if (!step || (cards.length !== step.count && !(step.optional && !cards.length))) return;
  command('act',{cards,match:state.match,revision:state.revision});
}

function showCard(entry, holderRole) {
  if (!entry) return;
  if (entry.kind === 'hero') return showRole({role:entry.code,title:entry.title});
  const kind = kinds.find(([key]) => key === entry.kind)?.[1] || '';
  const detail = entry.kind === 'basic' ? effects[entry.code] : '';
  const traits = entry.element ? ` · ${elements[entry.element]}系 · ${properties[entry.property]}` : '';
  const owners = (ownersByPrint.get(entry.id) || []).map(({hero,skills}) => {
    const mine = holderRole === hero.code;
    return `<section class="card-skill-owner${mine ? ' mine' : ''}"><h3>${html(hero.title)}${mine ? '（你）' : ''}</h3>${skillList(skills,hero.code)}</section>`;
  }).join('');
  document.querySelector('#card-detail').innerHTML = `${art(entry,'full','detail-art')}<div>
    <h2>${html(entry.title)}</h2><p>${html(kind + traits)}</p>${detail ? `<p>${html(detail)}</p>` : ''}${owners}</div>`;
  if (!cardDialog.open) cardDialog.showModal();
}

function showComponent(key) {
  const [title,file,description] = components[key];
  document.querySelector('#card-detail').innerHTML = `<img class="detail-component" alt="${title}原图" src="/art/components/${file}">
    <div><h2>${title}</h2><p>${description}</p></div>`;
  if (!cardDialog.open) cardDialog.showModal();
}

const printCanvas = printDialog.querySelector('.print-canvas');
const printZoom = document.querySelector('#print-zoom');
let printSeat = null;
function setPrintZoom(enlarged) {
  const picture = document.querySelector('#print-image');
  if (enlarged) {
    const width = Math.max(picture.naturalWidth,Math.round(picture.getBoundingClientRect().width * 1.6));
    printCanvas.style.setProperty('--print-width',width + 'px');
  }
  printCanvas.classList.toggle('enlarged',enlarged);
  printZoom.setAttribute('aria-pressed',String(enlarged));
  printZoom.textContent = enlarged ? '适合窗口' : '放大';
  printCanvas.scrollTo(0,0);
}
function openPrint(key, title, src) {
  const picture = document.querySelector('#print-image');
  document.querySelector('#print-title').textContent = title;
  picture.alt = title;
  picture.src = src || '/art/skills/' + key + '.webp';
  printSeat = seatHelp.matches(':popover-open') ? {seat:helpSeat,match:state.match} : null;
  if (printSeat) seatHelp.hidePopover();
  setPrintZoom(false);
  printDialog.showModal();
}
document.addEventListener('click',event => {
  const button = event.target.closest('[data-print-sheet],[data-print-exclusive],[data-anniv-sheet]');
  if (!button) return;
  if (button.dataset.annivSheet) { openPrint(button.dataset.annivSheet,button.dataset.title); return; }
  if (button.hasAttribute('data-print-exclusive')) {
    const [card,name] = exclusiveRules[Number(button.dataset.printExclusive)];
    const src = card === 'garden' ? null : '/atlas/' + byId.get(card).atlas;
    openPrint(card,name + ' · 专属牌',src);
    return;
  }
  const key = button.dataset.printSheet;
  const title = key === 'legend' ? '技能图标与六个时点' :
    heroByCode.get(Number(key)).title + (key === '108' ? ' · 節日魔導技能卡' : ' · 技能卡');
  openPrint(key,title);
});
printZoom.addEventListener('click',() => setPrintZoom(!printCanvas.classList.contains('enlarged')));
printDialog.addEventListener('close',() => {
  if (printDialog.open) return;
  const previous = printSeat;
  printSeat = null;
  if (previous && view === 'battle' && state.match === previous.match) showSeatHelp(previous.seat);
});

function placeSeatHelp() {
  const anchor = app.querySelector(`.seat-position [data-seat-help="${helpSeat}"]`);
  if (!anchor || !seatHelp.matches(':popover-open')) return;
  const seat = anchor.parentElement.getBoundingClientRect();
  const box = seatHelp.getBoundingClientRect();
  const pad = 8;
  const side = seat.right + box.width + pad * 2 <= innerWidth ? seat.right + pad : seat.left - box.width - pad;
  const x = Math.max(pad,Math.min(side,innerWidth-box.width-pad));
  const y = innerWidth < 580 ? innerHeight-box.height-pad : Math.max(pad,Math.min(seat.top-12,innerHeight-box.height-pad));
  Object.assign(seatHelp.style,{left:x+'px',top:Math.max(pad,y)+'px'});
}

function showSeatHelp(seat) {
  const player = state.seats?.find(item => item.seat === seat);
  if (!player) return;
  helpSeat = seat;
  document.querySelector('#seat-help-title').textContent = player.title + ' · 技能';
  const body = document.querySelector('#seat-help-rules');
  body.innerHTML = printedRole(player.role);
  seatHelp.showPopover();
  body.scrollTop = 0;
  placeSeatHelp();
  document.querySelector('#close-seat-help').focus({preventScroll:true});
}
document.querySelector('#close-seat-help').addEventListener('click',() => {
  seatHelp.hidePopover();
  app.querySelector(`.seat-position [data-seat-help="${helpSeat}"]`)?.focus({preventScroll:true});
});
window.addEventListener('resize',placeSeatHelp);
window.addEventListener('scroll',placeSeatHelp,{passive:true});

function returnToLobby() {
  if (requestInFlight) return;
  if (state.type === 'decision' || state.type === 'playback') {
    leaveDialog.returnValue = '';
    leaveDialog.showModal();
  } else command('stop',{});
}

function showRole(player) {
  if (!player) return;
  const entry = heroByCode.get(player.role);
  const attached = (player.exclusive || []).map(index => exclusiveCards[index]).filter(Boolean);
  const cards = [...new Map([...exclusiveCards.filter(([role]) => role === player.role),...attached]
    .map(card => [card[1],card])).values()];
  document.querySelector('#card-detail').innerHTML = `${art(entry,'full','detail-art')}<div>
    <h2>${html(player.title)}</h2>
    ${player.effects ? `<div class="chips">${renderStatus(player)}</div>` : ''}
    ${player.publicCover?.length ? `<div class="exclusive-cards">${player.publicCover.map(c=>{
      const face=battlePrint(c);
      return face ? `<button type="button" class="exclusive-card" data-printed="${face.id}">${art(face,'detail')}<span>${html(coverLabels[player.role])} · ${html(face.title)}</span></button>` : '';
    }).join('')}</div>` : ''}
    ${printedRole(player.role)}${exclusiveList(cards,attached)}
    ${!entry ? '<p>当前图鉴没有这位角色的卡面。</p>' : ''}</div>`;
  if (!cardDialog.open) cardDialog.showModal();
}

function exclusiveList(cards, attached) {
  if (!cards.length) return '';
  return `<div class="exclusive-cards">${cards.map(([,id,name]) => {
    const active = attached.some(card => card[1] === id);
    return `<button type="button" data-printed="${id}" class="exclusive-card ${active ? 'attached' : ''}">
      ${art(byId.get(id),'detail')}<span>${html(name)}${active ? ' · 生效中' : ''}</span></button>`;
  }).join('')}</div>`;
}

cardDialog.addEventListener('click',event => {
  const button = event.target.closest('[data-printed]');
  if (button) showCard(byId.get(Number(button.dataset.printed)));
});

leaveDialog.addEventListener('close',() => {
  if (leaveDialog.returnValue === 'leave') command('stop',{});
});
document.querySelector('#home').addEventListener('click',() => setView('battle'));
document.querySelector('#battle-tab').addEventListener('click',() => setView('battle'));
document.querySelector('#gallery-tab').addEventListener('click',() => setView('gallery'));

app.addEventListener('input',event => {
  if (event.target.id !== 'gallery-search') return;
  galleryQuery = event.target.value;
  drawGallery();
});
app.addEventListener('click',event => {
  const button = event.target.closest('button');
  if (!button) return;
  const data = button.dataset;
  if (data.mode) openPool(Number(data.mode));
  else if (data.seatHelp !== undefined) showSeatHelp(Number(data.seatHelp));
  else if (data.seatInfo !== undefined) showRole(state.seats.find(player => player.seat === Number(data.seatInfo)));
  else if (data.component) showComponent(data.component);
  else if (data.actionFilter) {
    actionCategory = data.actionFilter;
    pick = newPick();
    render();
  } else if (data.skill) selectMove('skill-' + data.skill);
  else if (data.move) selectMove(data.move);
  else if (data.branch !== undefined && legal) {
    const branch = legal.branches[Number(data.branch)];
    if (branch === undefined) return;
    const cards = pick.key === 'hand' ? pick.cards : [];
    pick = newPick(pick.key);
    pick.branch = branch;
    pick.cards = cards;
    render();
  } else if (data.energy !== undefined && legal?.usesEnergy) {
    const i = Number(data.energy), delta = Number(data.delta);
    if (delta > 0 ? !legal.addEnergy[i] : !pick.energy[i]) return;
    pick.energy[i] += delta;
    if (activeMove.skill !== ADVENTURERS_PARADISE) pick.targets = [];
    pick.effect = null;
    render();
  } else if (data.clearPick !== undefined) {
    pick = newPick();
    render();
  } else if (data.confirmPick !== undefined) {
    if (discardStep()) sendDiscard(pick.cards);
    else if (legal?.ready) submit(legal.ready.index);
  } else if (data.declineDiscard !== undefined && discardStep()?.optional) sendDiscard([]);
  else if (data.log !== undefined) {
    logOpen = !logOpen;
    render();
  }
  else if (data.role !== undefined) {
    selectedRole = Number(data.role);
    render();
    app.querySelector('.draft-card.chosen')?.focus({preventScroll:true});
  } else if (data.roleInfo !== undefined && selectedRole !== null) {
    const {id,title} = state.roles[selectedRole];
    showRole({role:id,title});
  } else if (data.confirmRole !== undefined && selectedRole !== null) submit(selectedRole);
  else if (data.return) returnToLobby();
  else if (data.skipEffects !== undefined) finishPlayback();
  else if (data.hand !== undefined || data.cover !== undefined || data.choiceCard !== undefined)
    selectCard(Number(data.hand ?? data.cover ?? data.choiceCard));
  else if (data.effect !== undefined && legal?.effects.has(Number(data.effect))) {
    const id = Number(data.effect);
    pick.effect = pick.effect === id ? null : id;
    render();
  } else if (data.seat !== undefined) {
    const seat = Number(data.seat);
    if (legal && (legal.targets.has(seat) || legal.replacements.has(seat) || pick.targets.includes(seat))) {
      pick.targets = selectTarget(pick.targets,seat,legal);
      pick.effect = null;
      render();
    } else if (!legal?.targets.size && !pick.targets.length) showRole(state.seats.find(player => player.seat === seat));
  }
  else if (data.printed !== undefined) showCard(byId.get(Number(data.printed)));
  else if (data.category) {
    category = data.category;
    render();
  }
});
app.addEventListener('contextmenu',event => {
  const target = event.target.closest('[data-hand], [data-cover], [data-effect]');
  if (!target) return;
  event.preventDefault();
  const id = Number(target.dataset.hand ?? target.dataset.cover ?? target.dataset.effect);
  const holderRole = target.hasAttribute('data-hand') ? state.seats.find(player => player.seat === 0)?.role : undefined;
  const card = state.hand.find(item => item.id === id) || state.coverCards?.find(item => item.id === id) ||
    state.seats.flatMap(seat => seat.effectCards || []).find(item => item.id === id);
  if (card) showCard(battlePrint(card),holderRole);
});
document.addEventListener('error',event => {
  const image = event.target;
  if (!(image instanceof HTMLImageElement) || image.dataset.atlas === undefined) return;
  missingAtlases.add(Number(image.dataset.atlas));
  image.parentElement?.classList.add('missing');
},true);

try {
  [cards,state] = await Promise.all([api('cards'),api('state')]);
  for (const entry of cards) {
    byId.set(entry.id,entry);
    if (entry.kind === 'hero') heroByCode.set(entry.code,entry);
    if (entry.kind === 'basic') {
      if (!basicByCode.has(entry.code)) basicByCode.set(entry.code,entry);
      for (const id of entry.deckIds || []) basicByDeckId.set(id,entry);
    }
  }
  indexPrintedOwners();
  render();
  if (state.type === 'working') await pollUntilDecision(refreshId);
  setInterval(() => { api('state').catch(() => {}); },60_000);
} catch (error) {
  update({type:'error',message:error.message});
}

