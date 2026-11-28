const layer = document.querySelector('#battle-effects');
const reducedMotion = matchMedia('(prefers-reduced-motion: reduce)');
const colors = ['#ffedcf','#9bffcf','#81d9ff','#ff8d63','#ffc47a','#ceb4ff','#ffe6a0','#d7a1ef'];
const phaseTitles = ['开始阶段','行动阶段','结束阶段'];
const specialActions = {
  purchase: {name:'购买', color:'#8fd8eb', icons:['gem','crystal'], detail:() => '摸 3 张牌'},
  refine: {name:'提炼', color:'#b8a4ff', icons:['crystal','gem'], detail:n => '提炼 ' + n + ' 颗星石'},
  synthesize: {name:'合成圣杯', color:'#f8ce78', icons:['cup'], detail:() => '消耗 3 颗星石 · 获得 1 圣杯'},
};
let timer;

export function centerOf(element) {
  if (!element) return null;
  const box = element.getBoundingClientRect();
  return {x:box.left + box.width / 2,y:box.top + box.height / 2};
}

export function clearBattleEffects() {
  clearTimeout(timer);
  timer = undefined;
  layer.replaceChildren();
  delete layer.dataset.playing;
  delete layer.dataset.event;
}

export function playBattleEffects(events, renderers, handOrigin, onEvent, onFinish) {
  clearBattleEffects();
  let index = 0;
  function playNext() {
    layer.replaceChildren();
    if (index === events.length) {
      clearBattleEffects();
      onFinish();
      return;
    }
    const event = events[index++];
    layer.dataset.playing = 'true';
    layer.dataset.event = event.id;
    onEvent(event);
    const area = document.querySelector('#play-area');
    const center = centerOf(area?.querySelector('.last-card') || area);
    const origin = event.kind === 'card' && event.source === 0 && event.card.id === handOrigin?.card
      ? handOrigin.point : null;
    const duration = center ? showEvent(event,renderers,origin,center) : 0;
    timer = setTimeout(playNext,duration);
  }
  playNext();
}

function place(className, point, color) {
  const node = document.createElement('div');
  node.className = className;
  node.style.left = point.x + 'px';
  node.style.top = point.y + 'px';
  node.style.setProperty('--fx-color',color);
  layer.append(node);
  return node;
}

function offset(node, from, to) {
  node.style.setProperty('--from-x',(from.x - to.x) + 'px');
  node.style.setProperty('--from-y',(from.y - to.y) + 'px');
}

function seatPoint(seat) {
  return centerOf(document.querySelector(`[data-seat="${seat}"]`));
}

function caption(text, point, color) {
  if (text) place('fx-caption',point,color).textContent = text;
}

function burst(point, from, color, card) {
  const node = place('fx-burst',point,color);
  const angle = Math.atan2(point.y - from.y,point.x - from.x) * 180 / Math.PI + 36;
  node.style.setProperty('--angle',angle + 'deg');
  if ([3,5].includes(card.name)) node.classList.add('fx-ward');
  else if (card.name < 6) node.classList.add('fx-spell');
}

function showEvent(event, renderers, origin, center) {
  const source = seatPoint(event.source);
  const target = seatPoint(event.target);
  const name = renderers.title(event.source);
  const labelPoint = {x:center.x,y:center.y + 54};
  const motion = !reducedMotion.matches;
  switch (event.kind) {
    case 'card': {
      const color = colors[event.card.element] || colors[0];
      const face = place('fx-card',center,color);
      face.dataset.event = event.id;
      face.innerHTML = renderers.card(event.card);
      offset(face,origin || source || center,center);
      const recipient = event.card.name === 5 ? source : target;
      if (recipient && motion) burst(recipient,center,color,event.card);
      caption(name + (target ? ' → ' + renderers.title(event.target) : ''),labelPoint,color);
      return 1450;
    }
    case 'purchase':
    case 'refine':
    case 'synthesize':
    case 'skill': {
      const action = specialActions[event.kind];
      const color = action?.color || '#f6c789';
      const point = {x:center.x,y:Math.max(94,center.y - 34)};
      const node = place('fx-skill',point,color);
      node.dataset.event = event.id;
      if (action) node.classList.add('fx-special', 'fx-' + event.kind);
      node.innerHTML = renderers.role(event.source);
      const info = document.createElement('div');
      info.className = 'fx-skill-info';
      const owner = document.createElement('span');
      owner.textContent = name;
      const skill = document.createElement('strong');
      skill.textContent = action?.name || renderers.skill(event.amount,event.source);
      info.append(owner,skill);
      if (action) {
        const detail = document.createElement('small');
        detail.className = 'fx-resources';
        detail.innerHTML = action.icons.map(renderers.icon).join('');
        detail.append(document.createTextNode(action.detail(event.amount)));
        info.append(detail);
      }
      const seats = event.targets || [];
      const targets = seats.map(renderers.title).filter(Boolean);
      if (targets.length) {
        const to = document.createElement('small');
        if (event.amount === 1102 && targets.length === 2)
          to.textContent = '伤害 ' + targets[0] + ' · 治疗 ' + targets[1];
        else if (event.amount === 3403)
          to.textContent = '移除治疗 ' + targets[0] + (targets[1] ? ' · 翻转水晶 ' + targets[1] : '');
        else to.textContent = '目标 ' + [...new Set(seats)].map(renderers.title).filter(Boolean).join('、');
        info.append(to);
      }
      node.append(info);
      return 1630;
    }
    case 'draw':
    case 'discard': {
      const draw = event.kind === 'draw';
      const seat = draw ? event.target : event.source;
      const color = draw ? '#9fd0e9' : '#e7ae96';
      const hand = seat === 0 ? centerOf(document.querySelector('.hand-cards')) : null;
      const player = (hand && hand.y < innerHeight - 15 ? hand : seatPoint(seat)) || center;
      const pile = centerOf(document.querySelector(draw ? '#draw-pile' : '#discard-pile')) || center;
      if (motion) for (let i = 0; i < Math.min(3,event.amount); ++i) {
        const node = place('fx-transfer',draw ? player : pile,color);
        node.dataset.event = event.id;
        node.style.animationDelay = i * 105 + 'ms';
        offset(node,draw ? pile : player,draw ? player : pile);
      }
      caption(`${renderers.title(seat)} ${draw ? '抽' : '弃'} ${event.amount} 张牌`,labelPoint,color);
      return 900;
    }
    case 'attack':
    case 'magic': {
      if (target) {
        const label = place('fx-damage',target,event.kind === 'magic' ? '#e5b1ff' : '#ffb298');
        label.dataset.event = event.id;
        label.textContent = `−${event.amount}`;
      }
      return 760;
    }
    case 'phase':
      caption(`${name} · ${phaseTitles[event.amount]}`,labelPoint,'#ddd0af');
      return 340;
    default:
      return 0;
  }
}
