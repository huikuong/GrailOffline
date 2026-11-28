import {printedCards} from './printed-skills.js';
import {anniversaryRules} from './anniversary-rules.js';

// Engine decision IDs can represent a branch of a skill or a choice between skills.
const branches = new Map([
  [1204,[1203]], [1531,[1503]], [1532,[1503]], [1904,[1901]],
  [2025,[2002,2005]], [2031,[2003]], [2046,[2004,2006]], [2209,[2208]],
  [2331,[2303]], [2352,[2351]], [2606,[2604,2605]], [2701,[2702,2704]],
  [2804,[2803]], [2805,[2803]], [2907,[2901,2902]],
]);

const byRole = new Map();
const byId = new Map();
const inherited = new Map([
  [223,[201,202]], [224,[1101,1102,1103,1104,1105]], [226,[701]],
  [227,[401,402,403,404,405,1601,1602]], [228,[101,102]], [234,[301,302]],
]);
for (const [role, rows] of Object.entries({...printedCards,...anniversaryRules})) {
  const sheet = new Map();
  for (const [id, timing, heading, text] of rows) {
    const rule = {id, timing, heading, name:heading.replace(/\{[^}]+\}/g,''), text};
    sheet.set(id,rule);
    if (!byId.has(id)) byId.set(id,rule);
  }
  byRole.set(Number(role),sheet);
}

export function ruleForId(id, role) {
  return byRole.get(role)?.get(id) ?? byId.get(id);
}
export function ruleIdsForRole(role) {
  return [...(byRole.get(role)?.keys() ?? [])];
}
export function matchingCardSkills(role, specialties = []) {
  const sheet = byRole.get(role);
  const copied = inherited.get(role);
  return specialties.filter(id => sheet?.has(id) || copied?.includes(id));
}
export function ruleIdsForEvent(id) {
  if (branches.has(id)) return branches.get(id);
  if (byId.has(id)) return [id];
  if (id >= 20100 && id < 23500) return [];
  return id > 9999 || id === 9061 ? ruleIdsForEvent(Math.floor(id / 10)) : [];
}
export function skillTitle(id, role) {
  const names = ruleIdsForEvent(id).map(key => ruleForId(key,role).name);
  return names.join(' / ') || '技能 #' + id;
}

// These responses have a second printed ability on the same native decision.
export function relatedRuleIds(id) {
  if (id === 3202) return [3202,3291];
  if (id === 3405) return [3405,3491];
  return ruleIdsForEvent(id);
}
