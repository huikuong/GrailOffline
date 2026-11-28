// First number: a cardDB copy. Remaining numbers: Workshop 2166943225 faces
// bearing the same name, element, property and printed hero skills.
const printGroups = [
  // Basic spells, including the marked Holy Lights.
  [0,453], [1,460], [2,461], [3,464], [4,502], [5,507], [6,457], [7,456],
  [8,458], [9,467], [10,505], [11,437,445], [13,439], [14,438,444],
  [16,436,440,441,446], [19,442,443], [22,508], [23,459], [24,454],
  [25,463], [26,468], [27,506], [28,509], [29,455], [30,462], [31,503],
  [32,510], [33,511], [34,466], [35,465], [36,501], [37,500], [38,504],
  // Dark attacks.
  [39,448,449,450,452], [43,447,451],
  // Earth attacks.
  [45,325,337], [47,322,336], [49,326,330,338,340,341], [54,328],
  [55,335,339], [57,321,329], [59,327,332,334], [62,323,333], [64,324,331],
  // Wind attacks.
  [66,300,311,312,314], [70,302,304,306], [73,310,319], [75,305,315,317],
  [78,301,307,309,316], [82,303,308,313,318,320],
  // Fire attacks.
  [87,364,366,405,411,414], [92,363,404,406,410], [96,367,368,400,401],
  [100,365,403,409,412], [104,402,407,408,413],
  // Thunder attacks.
  [108,423,425], [110,416,424,426,429,432], [115,421,428], [117,417,418,419,435],
  [121,415,420,430,434], [125,422,427,431,433],
  // Water attacks.
  [129,343,344,353,355], [133,348,354], [135,352,362], [137,342,347,358],
  [140,345,349,351,357,359,361], [146,346,350,356,360],
];

export function attachDeckCards(entries, database) {
  const variants = new Map();
  const variantById = new Map();
  for (const line of database.trim().split(/\r?\n/)) {
    const [id,,element,property,code,count,...skills] = line.trim().split(/\s+/).map(Number);
    const specialties = skills.slice(0,count);
    const key = [code,element,property,...specialties.slice().sort((a,b) => a-b)].join('/');
    if (!variants.has(key)) variants.set(key,{element,property,code,specialties,ids:[]});
    const variant = variants.get(key);
    variant.ids.push(id);
    variantById.set(id,variant);
  }

  const byPrint = new Map(entries.filter(entry => entry.kind === 'basic').map(entry => [entry.id,entry]));
  for (const [example,...printIds] of printGroups) {
    const variant = variantById.get(example);
    if (!variant) continue;
    const faces = printIds.map(id => byPrint.get(id)).filter(face => face && face.code === variant.code);
    if (!faces.length) continue;
    for (const face of faces) {
      Object.assign(face,{element:variant.element,property:variant.property,specialties:variant.specialties,deckIds:[]});
    }
    // Some identical copies share a scan. The playing deck always comes from cardDB.
    variant.ids.forEach((id,index) => faces[index % faces.length].deckIds.push(id));
  }
}
