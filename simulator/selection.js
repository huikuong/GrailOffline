// The native engine supplies legal outcomes. Partial choices only filter these outcomes.
export const ADVENTURERS_PARADISE = 1202;

export function groupMoves(options, category) {
  const moves = new Map();
  options.forEach((row, index) => {
    if (category !== 'all' && row.category !== 'respond' && row.category !== category) return;
    const skill = row.continuation ? 0 : row.skill;
    const key = skill ? 'skill-' + skill : row.cards.length ? 'hand' : 'move-' + row.move;
    if (!moves.has(key)) moves.set(key, {key, skill, title:row.move, rows:[]});
    moves.get(key).rows.push({...row, index, branch:key === 'hand' ? row.move : row.variant});
  });
  return moves;
}

export function newPick(key = null) {
  return {key, branch:null, cards:[], targets:[], energy:[0,0], effect:null};
}

function matches(ids, picked, ordered) {
  return picked.every((id, i) => ordered ? ids[i] === id : ids.includes(id));
}

function nextIds(rows, kind, picked, orderFlag) {
  const next = new Set();
  for (const row of rows) {
    const ids = row[kind];
    if (row[orderFlag]) {
      if (picked.length < ids.length) next.add(ids[picked.length]);
    } else {
      for (const id of ids) if (!picked.includes(id)) next.add(id);
    }
  }
  return next;
}

function paid(row, pick) {
  return !row.energy || row.energy.every((n, i) => n === pick.energy[i]);
}

export function legalPicks(move, pick) {
  const rows = move.key === 'hand' && pick.cards.length
    ? move.rows.filter(row => row.cards.includes(pick.cards[0])) : move.rows;
  const branches = [...new Set(rows.map(row => row.branch))];
  const branch = pick.branch ?? (branches.length === 1 ? branches[0] : null);
  const withCost = rows.filter(row => row.branch === branch && matches(row.cards, pick.cards, row.orderedCards) &&
    (!row.energy || row.energy.every((count, i) => count >= pick.energy[i])));
  const targetMatched = withCost.filter(row => matches(row.targets, pick.targets, row.orderedTargets));
  const possible = targetMatched.filter(row => pick.effect === null || row.effect === pick.effect);
  // The recipient and the stones of a single transfer may be picked in either order.
  const refiningForTeammate = move.skill === ADVENTURERS_PARADISE;
  const singleTargets = pick.targets.length === 1 ? withCost.filter(row =>
    (refiningForTeammate || paid(row, pick)) && row.cards.length === pick.cards.length) : [];
  const replacements = singleTargets.every(row => row.targets.length === 1)
    ? new Set(singleTargets.map(row => row.targets[0]).filter(id => id !== pick.targets[0])) : new Set();
  const funded = possible.filter(row => paid(row, pick));
  const withCards = funded.filter(row => row.cards.length === pick.cards.length);
  const withTargets = withCards.filter(row => row.targets.length === pick.targets.length);
  const ready = withTargets.find(row => (row.effect ?? null) === pick.effect);
  return {
    branches, branch, ready, replacements,
    cards:nextIds(funded, 'cards', pick.cards, 'orderedCards'),
    targets:nextIds(refiningForTeammate ? possible : withCards, 'targets', pick.targets, 'orderedTargets'),
    effects:new Set(targetMatched.filter(row => row.effect !== undefined && paid(row,pick) &&
      row.cards.length === pick.cards.length && row.targets.length === pick.targets.length).map(row => row.effect)),
    usesEnergy:possible.some(row => row.energy),
    addEnergy:[0,1].map(i => possible.some(row => row.energy && row.energy[i] > pick.energy[i])),
    orderedCards:possible.some(row => row.orderedCards),
    orderedTargets:possible.some(row => row.orderedTargets),
  };
}

export function toggleId(ids, id, ordered) {
  const index = ids.lastIndexOf(id);
  if (index < 0) return [...ids, id];
  return ordered ? ids.slice(0, index) : ids.filter(value => value !== id);
}

export function selectTarget(ids, seat, legal) {
  if (legal.replacements.has(seat)) return [seat];
  if (legal.orderedTargets && legal.targets.has(seat)) return [...ids, seat];
  return toggleId(ids, seat, legal.orderedTargets);
}
