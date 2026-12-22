'use strict';
// Reference screenplay importer for US-AUD-02: docs/DIALOGUE_DRAFT.md to a line database, the oracle the C++
// UTNWKScreenplayImporter must match. Node.js only, no packages, no arguments; runs from any folder.
// Output: Saved/Dialogue/lines.json (generated, ignored by Git). Exits 1 and writes nothing if the draft breaks a rule.
//
// Conventions read (DIALOGUE_DRAFT.md, "How to read this draft"):
//   ### <MISSION> <Title>                     a scene, one per required mission
//   **SPEAKER:** text                         a spoken line
//   > **Choice: prompt** / > - **Option.** …  a player choice; spoken options become lines tagged with the option
//   > **Variant, condition:** **A:** … **B:** …  lines that depend on earlier play; the phrase must have an entry in
//                                             tools/dialogue-conditions.json, written to the line as conditionJson
//   *(fixed line)*                            quoted from the bible; locked
//   *(beat)*, *(to Amos)*                     performance directions, kept out of the subtitle
//   {pm}                                      a forced phrase mark
// docs/SMALL_TALK.md becomes one more scene, `talk`: ## <Person>, then ### <Name>, after <MISSION> (", as Nell" when she is the one asking) or ### Again for what they
// say when nothing is new. Its conversations are listed in `talks`, in the order they are heard.
// IDs are <scene>_<speaker>_<sequence>, sequence in steps of 10 per scene and speaker (p01_nell_0010), so a writer
// can insert lines between two IDs. This reference build assigns IDs by order; the C++ importer keeps them stable
// by writing a trailing ^id tag back into the script (US-AUD-02 scope).
const fs = require('fs');
const path = require('path');

const root = path.resolve(__dirname, '..');
const draft = fs.readFileSync(path.join(root, 'docs/DIALOGUE_DRAFT.md'), 'utf8').replace(/\r\n/g, '\n');
const people = JSON.parse(fs.readFileSync(path.join(root, 'world-state/data/world.json'), 'utf8')).people;
const known = new Set(people.map(p => p.id));
const problems = [];

// Variant phrases to world-state conditions (tools/dialogue-conditions.json), checked against the content.
const { loadContent, checkCondition } = require(path.join(root, 'world-state/src/content.js'));
const BAND_NAMES = ['low', 'mid', 'high'];
const variantConditions = new Map(Object.entries(
  JSON.parse(fs.readFileSync(path.join(root, 'tools/dialogue-conditions.json'), 'utf8')).conditions
).map(([k, v]) => [k.toLowerCase(), v]));
{
  const { content, errors } = loadContent();
  if (!content) { console.error('import-screenplay: world-state content does not load:\n  ' + errors.join('\n  ')); process.exit(1); }
  const walk = (k, where) => {
    if (!k || typeof k !== 'object') return;
    for (const x of k.all || []) walk(x, where);
    for (const x of k.any || []) walk(x, where);
    if (k.not) walk(k.not, where);
    if ('band' in k) for (const b of [k.is, k.atLeast]) if (b !== undefined && !BAND_NAMES.includes(b)) problems.push(`${where}: band '${b}' is not low, mid or high`);
  };
  for (const [phrase, cond] of variantConditions) {
    checkCondition(content, cond, `dialogue-conditions "${phrase}"`, problems);
    walk(cond, `dialogue-conditions "${phrase}"`);
  }
}
const usedPhrases = new Set();

const SUBTITLE_MAX = 84;          // two lines of 42 characters (US-AUD-02)
// A year in brackets marks the same person in the 1891 memory: HARKER (1891).
const SPEECH = /\*\*([A-Z][A-Z .'-]*?(?: \(\d{4}\))?):\*\*\s*/g;
const speakerId = name => {
  const words = name.trim().toLowerCase().split(/\s+/);
  const hit = words.find(w => known.has(w));
  return hit || words.join('_').replace(/[^a-z_]/g, '');
};
const directions = s => [...s.matchAll(/\*\(([^)]*)\)\*/g)].map(m => m[1]).filter(d => d !== 'fixed line');
const subtitleOf = s => s.replace(/\*\([^)]*\)\*/g, '').replace(/\{pm\}/g, '').replace(/\*\*/g, '').replace(/\s+/g, ' ').trim();
// Phrase marks are character offsets into the finished subtitle. Forced {pm} marks are
// kept as a sentinel through the same clean-up the subtitle gets, so offsets line up.
const PM = '\u0001';
const phraseMarks = raw => {
  const kept = raw.replace(/\*\([^)]*\)\*/g, '').replace(/\*\*/g, '')
    .replace(/\s*\{pm\}\s*/g, m => (/\s/.test(m) ? PM + ' ' : PM))
    .replace(/\s+/g, ' ').trim();
  const marks = [];
  let out = '';
  for (const ch of kept) {
    if (ch === PM) { marks.push(out.trimEnd().length); continue; }
    out += ch;
  }
  out = out.trim();
  const re = /[.,;:?!—](?=\s|$)/g;
  let m;
  while ((m = re.exec(out))) if (!(m[0] === '.' && /\b(?:Mr|Mrs|Dr|St)$/.test(out.slice(0, m.index)))) marks.push(m.index + 1); // "Mr." does not end a phrase.
  return { text: out, marks: [...new Set(marks)].sort((a, b) => a - b) };
};

const scenes = [];
const lines = [];
const choices = [];
let variants = 0;
let scene = null;
let choice = null;
const seq = new Map();
const nextId = (sc, sp) => { const k = `${sc}_${sp}`; const n = (seq.get(k) || 0) + 10; seq.set(k, n); return `${k}_${String(n).padStart(4, '0')}`; };

const emitSegments = (text, base, lineNo) => {
  const parts = text.split(SPEECH);
  // parts: [before, SPEAKER, text, SPEAKER, text, ...]
  for (let i = 1; i < parts.length; i += 2) {
    const raw = parts[i + 1].trim();
    const year = (parts[i].match(/\((\d{4})\)/) || [])[1];
    const speaker = speakerId(parts[i].replace(/\s*\(\d{4}\)/, ''));
    const sub = subtitleOf(raw);
    if (!sub) { problems.push(`line ${lineNo}: ${parts[i]} has no words`); continue; }
    const pm = phraseMarks(raw);
    if (pm.text !== sub) problems.push(`line ${lineNo}: phrase-mark text does not match the subtitle`);
    const rec = {
      // The year goes into the ID, so the memory's lines never renumber the same speaker's present-day ones.
      id: nextId(scene.id, year ? `${year}_${speaker}` : speaker), scene: scene.id, mission: scene.mission, speaker, speakerName: parts[i].trim(),
      subtitle: sub, directions: directions(raw), fixed: /\*\(fixed line\)\*/.test(raw), phraseMarks: pm.marks,
      source: lineNo, ...base
    };
    if (!known.has(speaker)) rec.unlistedSpeaker = true;
    if (rec.subtitle.length > SUBTITLE_MAX && !rec.phraseMarks.some(p => p > 10 && p < rec.subtitle.length - 10)) problems.push(`line ${lineNo}: ${rec.id} is ${rec.subtitle.length} characters with no phrase mark to split at`);
    lines.push(rec);
  }
};

draft.split('\n').forEach((l, i) => {
  const lineNo = i + 1;
  const h = l.match(/^### (P0\d|C\d_\d{2}|E0\d) (.+)$/);
  if (h) { scene = { id: h[1].toLowerCase(), mission: h[1], title: h[2].trim() }; scenes.push(scene); choice = null; return; }
  if (/^#{1,3} /.test(l)) { if (!/^### /.test(l)) scene = scene && /^## /.test(l) ? null : scene; choice = null; return; }
  if (!scene) return;
  const ch = l.match(/^> \*\*Choice: (.+?)\*\*\s*$/);
  if (ch) { choice = { scene: scene.id, prompt: ch[1], options: [] }; choices.push(choice); return; }
  const opt = l.match(/^> - \*\*(.+?)\*\*\s*(.*)$/);
  if (opt && choice) {
    const label = opt[1].replace(/\.$/, '');
    choice.options.push(label);
    if (SPEECH.test(opt[2])) { SPEECH.lastIndex = 0; emitSegments(opt[2], { kind: 'choice', choicePrompt: choice.prompt, option: label }, lineNo); }
    SPEECH.lastIndex = 0;
    return;
  }
  const v = l.match(/^> \*\*Variant, (.+?):\*\*\s*(.*)$/);
  if (v) {
    variants++;
    const phrase = v[1].trim().toLowerCase();
    const cond = variantConditions.get(phrase);
    if (!cond) problems.push(`line ${lineNo}: variant "${v[1]}" has no entry in tools/dialogue-conditions.json`);
    else usedPhrases.add(phrase);
    emitSegments(v[2], { kind: 'variant', condition: v[1], ...(cond ? { conditionJson: JSON.stringify(cond) } : {}) }, lineNo);
    choice = null; return;
  }
  if (/^> /.test(l)) return; // notes
  if (/^\*\*[A-Z][A-Z .'-]*?(?: \(\d{4}\))?:\*\*/.test(l)) { choice = null; emitSegments(l, { kind: 'line' }, lineNo); }
});

// ---- small talk ----
const talks = [];
{
  const missions = new Set(scenes.map(x => x.mission));
  scene = { id: 'talk', mission: 'TALK', title: 'Small talk' };
  let who = null, talk = null;
  fs.readFileSync(path.join(root, 'docs/SMALL_TALK.md'), 'utf8').replace(/\r\n/g, '\n').split('\n').forEach((l, i) => {
    const at = `SMALL_TALK.md line ${i + 1}`;
    const person = l.match(/^## (.+)$/);
    if (person) { who = speakerId(person[1]); talk = null; if (!known.has(who)) problems.push(`${at}: nobody called ${person[1]}`); return; }
    const head = l.match(/^### (.+?)(?:, after (P0\d|C\d_\d{2}|E0\d))?(, as Nell)?\s*$/);
    if (head && who) {
      const again = head[1] === 'Again';
      if (!again && !missions.has(head[2])) problems.push(`${at}: "${head[1]}" does not say which mission it comes after`);
      talk = { with: who, title: head[1], ...(again ? { again: true } : { after: head[2] }), ...(head[3] ? { as: 'nell' } : {}), lines: [] };
      talks.push(talk);
      return;
    }
    if (!talk || !/^\*\*[A-Z]/.test(l)) return;
    const from = lines.length;
    emitSegments(l, { kind: 'line' }, i + 1);
    for (const r of lines.slice(from)) {
      if (r.speaker !== (talk.as || 'amos') && r.speaker !== who) problems.push(`${at}: ${r.speaker} speaks in ${who}'s conversation`);
      talk.lines.push(r.id);
    }
  });
  scenes.push(scene);
  for (const t of talks) if (!t.lines.length) problems.push(`SMALL_TALK.md: "${t.title}" has no lines`);
  for (const p of new Set(talks.map(t => `${t.with}${t.as ? ', as Nell' : ''}`))) if (talks.filter(t => `${t.with}${t.as ? ', as Nell' : ''}` === p && t.again).length !== 1) problems.push(`SMALL_TALK.md: ${p} needs one Again line`);
}

for (const c of choices) if (c.options.length < 2 || c.options.length > 3) problems.push(`${c.scene}: choice "${c.prompt}" has ${c.options.length} options (2 or 3 allowed)`);
const noTimer = new Set(['c2_05', 'c6_01', 'c6_05']);
for (const c of choices) if (noTimer.has(c.scene) && /timer|timed/i.test(c.prompt)) problems.push(`${c.scene}: choices here never have a timer`);
for (const phrase of variantConditions.keys()) if (!usedPhrases.has(phrase)) problems.push(`tools/dialogue-conditions.json: "${phrase}" is not used by any variant in the draft`);
const ids = new Set();
for (const r of lines) { if (ids.has(r.id)) problems.push(`duplicate id ${r.id}`); ids.add(r.id); }

if (problems.length) { console.error(`import-screenplay: ${problems.length} problem(s); nothing written.\n  ` + problems.join('\n  ')); process.exit(1); }
const out = { source: 'docs/DIALOGUE_DRAFT.md', notice: 'The Names We Keep: unofficial fan concept. Generated by node tools/import-screenplay.js; do not edit.', scenes, choices, talks, lines };
const target = path.join(root, 'Saved/Dialogue/lines.json');
fs.mkdirSync(path.dirname(target), { recursive: true });
fs.writeFileSync(target, JSON.stringify(out, null, 1) + '\n');
const speakers = [...new Set(lines.map(r => r.speaker))];
const unlisted = speakers.filter(s => !known.has(s));
console.log(`import-screenplay: ${lines.length} lines in ${scenes.length} scenes, ${choices.length} choices, ${talks.length} small talks, ${variants} variants, ${lines.filter(r => r.fixed).length} fixed, ${speakers.length} speakers (${unlisted.length} not in world.json: ${unlisted.join(', ')}). Wrote ${path.relative(root, target)}.`);
