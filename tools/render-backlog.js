// Renders the code backlog: docs/backlog/README.md plus docs/backlog/stories/*.md
// into docs/BACKLOG.html (the page) and docs/BACKLOG.csv (Jira import).
// Usage, from any folder: node tools/render-backlog.js
// Needs Node.js only, no packages. Validates every story against the story map in the README,
// the story template, the requirement IDs in the source documents and the dependency order,
// and exits with code 1 (writing nothing) if anything is wrong.
'use strict';
const fs = require('fs');
const path = require('path');
const root = path.join(__dirname, '..');
const docs = path.join(root, 'docs');
const backlogDir = path.join(docs, 'backlog');
const storyDir = path.join(backlogDir, 'stories');
const OUT_HTML = path.join(docs, 'BACKLOG.html');
const OUT_CSV = path.join(docs, 'BACKLOG.csv');
const read = f => fs.readFileSync(f, 'utf8').replace(/\r/g, '');

const errors = [];
const warnings = [];
const err = (where, msg) => errors.push(`${where}: ${msg}`);
const warn = (where, msg) => warnings.push(`${where}: ${msg}`);

// ---------- shared helpers ----------
const esc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const inline = s => {
  const codes = [];
  s = esc(s).replace(/`([^`]+)`/g, (_, c) => { codes.push(c); return `\u0000${codes.length - 1}\u0000`; });
  s = s.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
  s = s.replace(/(^|[\s(])\*([^*\s][^*]*)\*/g, '$1<em>$2</em>');
  s = s.replace(/\b(US-[A-Z]{2,3}-\d{2})\b/g, (m) => `<a href="#${m.toLowerCase()}">${m}</a>`);
  return s.replace(/\u0000(\d+)\u0000/g, (_, i) => `<code>${codes[i]}</code>`);
};
const slug = s => s.toLowerCase().replace(/&amp;|&/g, '').replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
const cellsOf = r => r.trim().replace(/^\||\|$/g, '').split('|').map(c => c.trim());
const MS = ['M0', 'M1', 'M2', 'M3', 'M4', 'M5'];
const msIndex = m => MS.indexOf(m);
const SECTIONS = ['Story', 'Context', 'Scope', 'Acceptance criteria', 'Technical approach', 'Budgets and headroom', 'Test plan', 'Out of scope', 'Risks and open questions'];
const FIELDS = ['Department', 'Epic', 'Milestone', 'Priority', 'Estimate', 'Depends on', 'Traces to', 'Missions'];
const MISSIONS = new Set(['P01', 'P02', ...[1, 2, 3, 4, 5, 6].flatMap(c => [1, 2, 3, 4, 5].map(n => `C${c}_0${n}`)), 'E01', 'E02', 'E03', 'E04']);

// Minimal Markdown block renderer used for the README and story sections.
function blocks(md, opts = {}) {
  const lines = md.split('\n');
  let html = '', para = [], list = null;
  const flushPara = () => { if (para.length) { html += `<p>${inline(para.join(' '))}</p>\n`; para = []; } };
  const flushList = () => { if (list) { html += `<${list.t}${list.cls ? ` class="${list.cls}"` : ''}>${list.items.map(i => `<li>${inline(i)}</li>`).join('')}</${list.t}>\n`; list = null; } };
  const flush = () => { flushPara(); flushList(); };
  for (let i = 0; i < lines.length; i++) {
    const l = lines[i];
    if (/^```/.test(l)) {
      flush();
      const buf = [];
      i++;
      while (i < lines.length && !/^```/.test(lines[i])) { buf.push(lines[i]); i++; }
      html += `<pre><code>${esc(buf.join('\n'))}</code></pre>\n`;
      continue;
    }
    if (/^---\s*$/.test(l)) { flush(); continue; }
    if (/^### /.test(l)) { flush(); html += `<h3>${inline(l.slice(4).trim())}</h3>\n`; continue; }
    if (/^\|/.test(l)) {
      flush();
      const rows = [];
      while (i < lines.length && /^\|/.test(lines[i])) { rows.push(lines[i]); i++; }
      i--;
      const head = cellsOf(rows[0]);
      const body = rows.slice(2).map(cellsOf);
      const wide = head.length >= 5;
      html += `<div class="tw"><table class="${wide ? 'wide' : 'stack'}"><thead><tr>${head.map(h => `<th>${inline(h)}</th>`).join('')}</tr></thead><tbody>${body.map(r => `<tr>${r.map((c, k) => `<td data-l="${esc(head[k] || '')}"><span>${inline(c)}</span></td>`).join('')}</tr>`).join('')}</tbody></table></div>\n`;
      continue;
    }
    const ul = l.match(/^- (.*)/), ol = l.match(/^\d+\. (.*)/);
    if (ul || ol) {
      flushPara();
      const t = ul ? 'ul' : 'ol';
      if (!list || list.t !== t) { flushList(); list = { t, items: [], cls: opts.listClass }; }
      list.items.push((ul || ol)[1]);
      continue;
    }
    if (/^\s*$/.test(l)) { flush(); continue; }
    flushList();
    para.push(l.trim());
  }
  flush();
  return html;
}

// ---------- known requirement IDs ----------
const pipeline = read(path.join(docs, 'CHARACTER_PIPELINE_REQUIREMENTS.md'));
const agentsMd = read(path.join(root, 'AGENTS.md'));
const KNOWN = new Set();
for (const m of pipeline.matchAll(/\b(RIG|CLO|CAP|INT|INP|PHY|DLG|CIN|HRS)-\d{2}\b/g)) KNOWN.add(m[0]);
for (const m of (pipeline + agentsMd).matchAll(/\bD-(CH|WS)-\d{2}\b/g)) KNOWN.add(m[0]);
const ID_FAMILY = /\b(?:D-(?:CH|WS)|RIG|CLO|CAP|INT|INP|PHY|DLG|CIN|HRS)-\d{2}\b/g;

// ---------- README: story map, team, milestones ----------
const readme = read(path.join(backlogDir, 'README.md'));
const sectionOf = (md, heading) => {
  const re = new RegExp(`^## ${heading}\\s*$`, 'm');
  const m = md.match(re);
  if (!m) return '';
  const rest = md.slice(m.index + m[0].length);
  const next = rest.search(/^## /m);
  return next < 0 ? rest : rest.slice(0, next);
};
const tableRows = md => md.split('\n').filter(l => /^\|/.test(l)).slice(2).map(cellsOf);
const MAP = new Map();
for (const r of tableRows(sectionOf(readme, 'Story map'))) {
  const [id, title, dept, epic, ms, prio, deps] = r;
  MAP.set(id, { id, title, dept, epic, ms, prio, deps: deps === 'none' ? [] : deps.split(',').map(s => s.trim()) });
}
const TEAM = tableRows(sectionOf(readme, 'The agent team')).map(r => ({ agent: r[0].replace(/`/g, ''), dept: r[1], prefix: r[2], owns: r[3] }));
const MILESTONES = tableRows(sectionOf(readme, 'Milestones')).map(r => ({ id: r[0].split(' ')[0], name: r[0].replace(/^M\d\s*/, ''), delivers: r[1], exit: r[2] }));
const EPICS = new Map(tableRows(sectionOf(readme, 'Epics')).map(r => [r[0], r[1]]));
if (MAP.size === 0) err('README', 'story map table not found');

// ---------- stories ----------
const deptFiles = fs.existsSync(storyDir) ? fs.readdirSync(storyDir).filter(f => f.endsWith('.md')) : [];
const ORDER = ['ENG', 'TLS', 'NAR', 'WLD', 'REN', 'ANI', 'HOR', 'AI', 'GPL', 'AUD', 'CIN', 'UI', 'QA'];
deptFiles.sort((a, b) => (ORDER.indexOf(a.replace('.md', '')) + 99) % 99 - (ORDER.indexOf(b.replace('.md', '')) + 99) % 99);
const DEPTS = [];
const STORIES = new Map();
for (const f of deptFiles) {
  const md = read(path.join(storyDir, f));
  const where = `stories/${f}`;
  const titleLine = md.match(/^# (.+)$/m);
  const parts = md.split(/^## (?=US-)/m);
  const intro = parts[0].replace(/^# .+$/m, '').trim();
  const dept = { file: f, prefix: f.replace('.md', ''), title: titleLine ? titleLine[1].replace(/ stories$/, '') : f, intro, stories: [] };
  if (!titleLine) err(where, 'missing "# <Department> stories" title line');
  if (/\|/.test(md)) err(where, 'contains the "|" character, which the template forbids');
  for (const raw of parts.slice(1)) {
    const head = raw.match(/^(US-[A-Z]{2,3}-\d{2}): (.+)$/m);
    if (!head) { err(where, `bad story heading near "${raw.slice(0, 40)}"`); continue; }
    const s = { id: head[1], title: head[2].trim(), file: f, fields: {}, sections: {}, order: [], text: raw };
    const w = `${s.id}`;
    const lines = raw.split('\n').slice(1);
    let cur = null;
    for (const l of lines) {
      const fm = !cur && l.match(/^- \*\*([^*]+):\*\* (.*)$/);
      if (fm) { s.fields[fm[1].trim()] = fm[2].trim(); continue; }
      const sm = l.match(/^\*\*([^*]+)\.\*\*\s*(.*)$/);
      if (sm && SECTIONS.includes(sm[1])) { cur = sm[1]; s.order.push(cur); s.sections[cur] = sm[2] ? [sm[2]] : []; continue; }
      if (cur) s.sections[cur].push(l);
    }
    for (const k of Object.keys(s.sections)) s.sections[k] = s.sections[k].join('\n').trim();
    // template checks
    for (const k of FIELDS) if (!s.fields[k]) err(w, `missing field "${k}"`);
    const fieldOrder = Object.keys(s.fields);
    if (FIELDS.every(k => s.fields[k]) && fieldOrder.join() !== FIELDS.join()) err(w, `fields out of order: ${fieldOrder.join(', ')}`);
    for (const k of SECTIONS) if (!(k in s.sections)) err(w, `missing section "${k}."`);
    if (s.order.length === SECTIONS.length && s.order.join() !== SECTIONS.join()) err(w, 'sections out of order');
    const est = (s.fields.Estimate || '').match(/^(\d+(?:\.\d+)?) \/ (\d+(?:\.\d+)?) \/ (\d+(?:\.\d+)?) engineer-weeks/);
    if (!est) err(w, `estimate not in "L / M / H engineer-weeks" form: "${s.fields.Estimate}"`);
    else {
      s.est = { lo: +est[1], mid: +est[2], hi: +est[3] };
      if (!(s.est.lo <= s.est.mid && s.est.mid <= s.est.hi)) err(w, 'estimate must be low <= likely <= high');
      if (s.est.mid > 8) err(w, `likely estimate ${s.est.mid} is over the 8-week split rule`);
    }
    const bud = s.sections['Budgets and headroom'] || '';
    for (const k of ['Budget:', 'Capacity headroom:', 'Extension headroom:', 'Schedule headroom:']) if (!new RegExp(`^- ${k}`, 'm').test(bud)) err(w, `"Budgets and headroom." lacks a bullet starting "${k}"`);
    const ac = (s.sections['Acceptance criteria'] || '').split('\n').filter(l => /^\d+\. /.test(l)).length;
    if (ac < 4 || ac > 8) err(w, `${ac} acceptance criteria (template asks for 4 to 8)`);
    s.deptAgent = ((s.fields.Department || '').match(/`([a-z-]+)`/) || [])[1] || '';
    s.epic = ((s.fields.Epic || '').match(/^(EP-\d{2})/) || [])[1] || '';
    s.ms = (s.fields.Milestone || '').trim();
    s.prio = (s.fields.Priority || '').trim();
    s.deps = /^none$/i.test(s.fields['Depends on'] || '') ? [] : (s.fields['Depends on'] || '').split(',').map(x => x.trim()).filter(Boolean);
    s.words = raw.split(/\s+/).filter(Boolean).length;
    if (s.words < 600) warn(w, `only ${s.words} words (template aims for 700 to 1,100)`);
    if (/\betc\.?(?=\W)/i.test(raw)) warn(w, 'uses "etc."');
    // story map agreement
    const m = MAP.get(s.id);
    if (!m) err(w, 'not in the story map');
    else {
      if (m.title !== s.title) err(w, `title "${s.title}" differs from the story map "${m.title}"`);
      if (m.dept !== s.deptAgent) err(w, `department agent "${s.deptAgent}" differs from the story map "${m.dept}"`);
      if (m.epic !== s.epic) err(w, `epic "${s.epic}" differs from the story map "${m.epic}"`);
      if (m.ms !== s.ms) err(w, `milestone "${s.ms}" differs from the story map "${m.ms}"`);
      if (m.prio !== s.prio) err(w, `priority "${s.prio}" differs from the story map "${m.prio}"`);
      if ([...m.deps].sort().join() !== [...s.deps].sort().join()) err(w, `depends on "${s.deps.join(', ')}" differs from the story map "${m.deps.join(', ')}"`);
    }
    // requirement IDs and mission IDs anywhere in the story
    for (const id of new Set(raw.match(ID_FAMILY) || [])) if (!KNOWN.has(id)) err(w, `references ${id}, which no source document defines`);
    for (const t of new Set(raw.match(/\b(?:P0\d|C\d_\d{2}|E0\d)\b/g) || [])) if (!MISSIONS.has(t)) err(w, `mission ID ${t} is not one of the bible's 36`);
    for (const t of new Set(raw.match(/\bT(\d{1,2})\b/g) || [])) if (+t.slice(1) > 10 || +t.slice(1) < 1) warn(w, `P01 test ${t} is outside T1 to T10`);
    if (STORIES.has(s.id)) err(w, 'duplicate story ID');
    STORIES.set(s.id, s);
    dept.stories.push(s);
  }
  DEPTS.push(dept);
}
for (const id of MAP.keys()) if (!STORIES.has(id)) err(id, 'in the story map but no story file contains it');
// dependency checks on the map itself
for (const m of MAP.values()) for (const d of m.deps) {
  const dm = MAP.get(d);
  if (!dm) err(m.id, `depends on unknown ${d}`);
  else if (msIndex(dm.ms) > msIndex(m.ms)) err(m.id, `depends on ${d} in a later milestone (${dm.ms} after ${m.ms})`);
}
// cycle check
{
  const state = new Map();
  const visit = (id, trail) => {
    if (state.get(id) === 2) return;
    if (state.get(id) === 1) { err(id, `dependency cycle: ${[...trail, id].join(' -> ')}`); return; }
    state.set(id, 1);
    for (const d of (MAP.get(id) || { deps: [] }).deps) visit(d, [...trail, id]);
    state.set(id, 2);
  };
  for (const id of MAP.keys()) visit(id, []);
}

if (errors.length) {
  console.error(`render-backlog: ${errors.length} problem(s); nothing written.\n` + errors.map(e => '  ' + e).join('\n'));
  if (warnings.length) console.error('Warnings:\n' + warnings.map(e => '  ' + e).join('\n'));
  process.exit(1);
}

// ---------- derived figures ----------
const all = [...STORIES.values()];
const sum = (xs, k) => xs.reduce((a, s) => a + (s.est ? s.est[k] : 0), 0);
const unblocks = new Map(all.map(s => [s.id, []]));
for (const s of all) for (const d of s.deps) unblocks.get(d) && unblocks.get(d).push(s.id);
const words = all.map(s => s.words);
const fmtN = n => (Math.round(n * 10) / 10).toLocaleString('en-GB');
const teamByAgent = new Map(TEAM.map(t => [t.agent, t]));
const deptName = a => (teamByAgent.get(a) || { dept: a }).dept;

// ---------- story map grid (the picture) ----------
const grid = `<div class="gridwrap"><div class="grid" style="--cols:${MS.length}">
<div class="gh corner">Department</div>${MS.map(m => {
  const xs = all.filter(s => s.ms === m);
  const ms = MILESTONES.find(x => x.id === m) || { name: '' };
  return `<div class="gh"><b>${m}</b><span>${esc(ms.name)}</span><span class="wk">${xs.length} stories, ${fmtN(sum(xs, 'mid'))} wk likely</span></div>`;
}).join('')}
${DEPTS.map(d => {
  const agent = d.stories[0] ? d.stories[0].deptAgent : '';
  return `<div class="rh"><b>${esc(d.title)}</b><code>${esc(agent)}</code></div>${MS.map(m => {
    const xs = d.stories.filter(s => s.ms === m);
    return `<div class="cell">${xs.map(s => `<a class="chip" href="#${s.id.toLowerCase()}"><b>${s.id.replace('US-', '')}</b> ${esc(s.title)}</a>`).join('')}</div>`;
  }).join('')}`;
}).join('\n')}
</div></div>`;

// ---------- story cards ----------
const depLinks = ids => ids.length ? ids.map(i => `<a href="#${i.toLowerCase()}">${i}</a>`).join(', ') : 'none';
const card = s => `<article class="story" id="${s.id.toLowerCase()}" data-dept="${s.deptAgent}" data-ms="${s.ms}">
<header><span class="sid">${s.id}</span><h3>${esc(s.title)}</h3></header>
<dl class="meta">
<div><dt>Milestone</dt><dd>${s.ms}</dd></div>
<div><dt>Priority</dt><dd>${esc(s.prio)}</dd></div>
<div><dt>Estimate</dt><dd>${s.est.lo} / <b>${s.est.mid}</b> / ${s.est.hi} wk</dd></div>
<div><dt>Epic</dt><dd>${esc(s.epic)} ${esc(EPICS.get(s.epic) || '')}</dd></div>
<div class="wide"><dt>Depends on</dt><dd>${depLinks(s.deps)}</dd></div>
<div class="wide"><dt>Unblocks</dt><dd>${depLinks(unblocks.get(s.id))}</dd></div>
<div class="wide"><dt>Traces to</dt><dd>${inline(s.fields['Traces to'])}</dd></div>
<div class="wide"><dt>Missions</dt><dd>${inline(s.fields.Missions)}</dd></div>
</dl>
<div class="body">${SECTIONS.map(k => `<section class="sec sec-${slug(k)}"><h4>${k}</h4>${blocks(s.sections[k])}</section>`).join('')}</div>
</article>`;

const storiesHtml = DEPTS.map(d => {
  const agent = d.stories[0] ? d.stories[0].deptAgent : '';
  return `<section class="band dept" id="dept-${slug(d.prefix)}" data-dept="${agent}"><div class="wrap">
<div class="dh"><h2>${esc(d.title)}</h2><p class="dmeta"><code>${esc(agent)}</code>, ${d.stories.length} stories, ${fmtN(sum(d.stories, 'mid'))} engineer-weeks likely (${fmtN(sum(d.stories, 'lo'))} to ${fmtN(sum(d.stories, 'hi'))})</p></div>
${blocks(d.intro)}
${d.stories.map(card).join('\n')}
</div></section>`;
}).join('\n');

// ---------- README sections ----------
const readmeSections = ['Summary', 'The agent team', 'Contracts between departments', 'Milestones', 'Epics', 'Story template', 'Estimation', 'Headroom policy', 'Definition of Ready', 'Definition of Done'];
const readmeHtml = id => {
  const body = sectionOf(readme, id);
  return `<section class="band rd" id="${slug(id)}"><div class="wrap"><h2>${esc(id)}</h2>${blocks(body)}</div></section>`;
};

// ---------- filters ----------
const filters = `<div class="filters" role="group" aria-label="Filter stories">
<span class="fl">Department</span>${DEPTS.map(d => { const a = d.stories[0] ? d.stories[0].deptAgent : ''; return `<button type="button" class="f" data-k="dept" data-v="${a}" aria-pressed="false">${esc(d.title)}</button>`; }).join('')}
<span class="fl">Milestone</span>${MS.map(m => `<button type="button" class="f" data-k="ms" data-v="${m}" aria-pressed="false">${m}</button>`).join('')}
<button type="button" id="clear" class="clr">Show all</button><span id="count" class="cnt" aria-live="polite"></span>
</div>`;

const totals = { n: all.length, depts: DEPTS.length, lo: sum(all, 'lo'), mid: sum(all, 'mid'), hi: sum(all, 'hi') };
const page = `<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Names We Keep code backlog</title>
<meta name="claude:search" content="The code backlog for an original Western narrative game on Unreal Engine 5.8 for a Windows laptop: a team of department agents, contracts between departments, five milestones, and ${totals.n} detailed user stories with acceptance criteria, estimates and headroom. A story map grid by department and milestone, with filters. Also called a product backlog, sprint plan, agile user stories or production plan.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=League+Gothic&family=Newsreader:ital,opsz,wght@0,6..72,400;0,6..72,600;1,6..72,400&display=swap" rel="stylesheet">
<style>
/* VOICE work: a production backlog an engineering team plans from; dense, exact, scannable
   IDEA a print shop's job board: every job ruled into its column, set in type, marked in card red
   PICTURE the story map: thirteen departments by five milestones, every story a set line in its cell
   COLOUR newsprint white, ink and card red, the same as the project's other pages; ink masthead band
   TYPE League Gothic + Newsreader
   LAYOUT masthead with figures, the story map grid full width beneath; phone: the grid scrolls sideways under the title */
:root{color-scheme:light dark;--bg:light-dark(#fbfaf7,#14120f);--ink:light-dark(#1a1714,#ece7dd);--mute:light-dark(#5b544b,#aaa296);--hair:light-dark(#dcd6cb,#38332c);--panel:light-dark(#f2efe9,#1c1915);--red:light-dark(#b3192b,#f2695e);--band:#171410;--bink:#efe9de;--bmute:#b5ad9f;--disp:"League Gothic","Arial Narrow",sans-serif;--text:"Newsreader",Georgia,serif}
:root[data-theme=light]{color-scheme:light}
:root[data-theme=dark]{color-scheme:dark}
*{box-sizing:border-box;min-width:0}
html{scroll-padding-top:120px}
body{margin:0;background:var(--bg);color:var(--ink);font:16.5px/1.6 var(--text);font-variant-numeric:lining-nums;overflow-x:clip}
a{color:inherit;text-underline-offset:3px}
a:hover{color:var(--red)}
:focus-visible{outline:2px solid var(--red);outline-offset:2px}
.wrap{max-width:1240px;margin:0 auto}
.band{padding-block:clamp(24px,3.5vw,48px);padding-left:max(5vw,16px,env(safe-area-inset-left,0px));padding-right:max(5vw,16px,env(safe-area-inset-right,0px))}
.mast{background:var(--band);color:var(--bink)}
.mast h1{font:400 clamp(56px,8vw,104px)/1 var(--disp);margin:0;text-wrap:balance}
.lede{display:grid;grid-template-columns:minmax(0,1.2fr) minmax(0,1fr);gap:14px 44px;margin-top:14px;align-items:end}
.lede p{margin:0;color:var(--bmute);font-size:15px}
.lede p:first-child{color:var(--bink);font-size:clamp(17px,1.5vw,19px)}
.figs{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:12px;margin-top:22px;border-top:1px solid #4a433a;padding-top:14px}
.figs b{display:block;font:400 44px/1 var(--disp)}
.figs span{font-size:13px;color:var(--bmute);line-height:1.3;display:block}
.gridwrap{overflow-x:auto;margin-top:26px}
.grid{display:grid;grid-template-columns:minmax(150px,1fr) repeat(var(--cols),minmax(160px,1.3fr));gap:3px;min-width:980px}
.gh{background:#2a251f;padding:10px 12px;font-size:13px;color:var(--bmute);line-height:1.3}
.gh b{display:block;font:400 28px/1 var(--disp);color:var(--bink)}
.gh span{display:block}
.gh .wk{color:var(--bink);margin-top:4px}
.gh.corner{display:flex;align-items:flex-end;font:400 20px/1 var(--disp);color:var(--bink)}
.rh{background:#221e19;padding:10px 12px;font-size:13px;line-height:1.3}
.rh b{display:block;font:400 19px/1.1 var(--disp);color:var(--bink);font-weight:400}
.rh code{color:var(--bmute);font-size:12.5px}
.cell{background:#1e1a16;padding:6px;display:flex;flex-direction:column;gap:4px}
.chip{display:block;padding:5px 7px;background:#f3f1ec;color:#1a1714;text-decoration:none;font-size:13px;line-height:1.3;border-left:3px solid #b3192b}
.chip b{font-weight:600}
.chip:hover{background:#fff;color:#b3192b}
.nav{background:var(--bg);border-bottom:1px solid var(--hair);padding-block:0;z-index:5}
@media(min-width:900px){.nav{position:sticky;top:0}}
.scroll{display:flex;gap:2px;overflow-x:auto;white-space:nowrap}
.scroll a{flex:none;display:inline-flex;align-items:center;min-height:46px;padding:0 10px;text-decoration:none;font:400 19px/1 var(--disp)}
.rd:nth-of-type(even){background:var(--panel)}
h2{font:400 clamp(36px,4.2vw,48px)/1.03 var(--disp);margin:0 0 18px;border-top:5px solid var(--ink);padding-top:14px;position:relative;text-wrap:balance}
h2::before{content:"";position:absolute;left:0;right:0;top:3px;border-top:1px solid var(--ink)}
h3{font-size:20px;font-weight:600;margin:24px 0 8px}
p,ul,ol{max-width:80ch}
p{margin:0 0 12px}
li{margin-bottom:5px}
code{font-size:.9em;background:var(--panel);padding:1px 4px;border-radius:2px;overflow-wrap:anywhere}
pre{overflow-x:auto;background:var(--panel);padding:14px;font-size:14px;line-height:1.45}
pre code{background:none;padding:0}
.tw{overflow-x:auto;margin:6px 0 18px}
table{width:100%;border-collapse:collapse;font-size:15px}
table.wide{min-width:820px}
th{text-align:left;font-weight:600;font-size:13.5px;color:var(--mute);border-bottom:2px solid var(--ink);padding:7px 9px;vertical-align:bottom}
td{border-bottom:1px solid var(--hair);padding:8px 9px;vertical-align:top}
td:first-child{font-weight:600;white-space:nowrap}
.filters{display:flex;flex-wrap:wrap;gap:6px;align-items:center;padding:10px 0}
.fl{font-size:13px;color:var(--mute);margin:0 4px 0 10px}
.fl:first-child{margin-left:0}
.f,.clr{appearance:none;border:1px solid var(--hair);background:var(--bg);color:var(--ink);font:14px/1 var(--text);padding:8px 10px;min-height:36px;cursor:pointer;border-radius:2px}
.f[aria-pressed=true]{background:var(--ink);color:var(--bg);border-color:var(--ink)}
.clr{border-color:var(--red);color:var(--red)}
.cnt{font-size:14px;color:var(--mute);margin-left:8px}
.dept:nth-of-type(even){background:var(--panel)}
.dh{display:grid;grid-template-columns:minmax(0,1fr) auto;align-items:end;gap:8px 24px}
.dh h2{grid-column:1/-1}
.dmeta{color:var(--mute);font-size:15px;margin:0 0 14px}
.story{border-top:2px solid var(--ink);padding-top:14px;margin:34px 0 10px;scroll-margin-top:110px}
.story header{display:flex;flex-wrap:wrap;align-items:baseline;gap:4px 14px}
.sid{font-weight:600;color:var(--red);font-size:15px}
.story h3{font:400 clamp(28px,3vw,36px)/1.05 var(--disp);margin:0}
.meta{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:8px 20px;margin:12px 0 4px;padding:12px 0;border-bottom:1px solid var(--hair);font-size:14.5px}
.meta div{margin:0}
.meta .wide{grid-column:1/-1;display:grid;grid-template-columns:8em minmax(0,1fr);gap:12px}
.meta dt{font-weight:600;color:var(--mute);font-size:13px}
.meta dd{margin:0}
.body{columns:2 460px;column-gap:44px;margin-top:10px}
.sec{break-inside:avoid-column;margin-bottom:14px}
.sec h4{font:600 14px/1.3 var(--text);color:var(--mute);margin:10px 0 4px;text-transform:none}
.sec p,.sec ul,.sec ol{font-size:15.5px;margin-bottom:8px}
.sec-story p{font-size:17.5px;line-height:1.5}
.sec-acceptance-criteria ol{padding-left:1.4em}
.sec-acceptance-criteria li::marker{color:var(--red);font-weight:600}
.sec-acceptance-criteria,.sec-story,.sec-budgets-and-headroom{break-inside:auto}
.hidden{display:none!important}
.foot{background:var(--band);color:var(--bmute);font-size:14.5px}
@media(max-width:900px){.lede{grid-template-columns:minmax(0,1fr)}.meta{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media(max-width:600px){.figs{grid-template-columns:repeat(2,minmax(0,1fr))}.meta .wide{grid-template-columns:minmax(0,1fr);gap:0}table{font-size:14px}th,td{padding:6px 4px}td:first-child{white-space:normal}.stack thead{display:none}.stack tr{display:grid;padding-block:10px;border-bottom:1px solid var(--hair)}.stack td{display:grid;grid-template-columns:7.5em minmax(0,1fr);gap:10px;border:0;padding:3px 0}.stack td::before{content:attr(data-l);font-weight:600;color:var(--mute);font-size:13px}}
</style>
</head>
<body>
<header class="mast band"><div class="wrap">
<h1>Code backlog</h1>
<div class="lede">
<p>Fifteen agents, one per code department plus a producer and a technical director, and ${totals.n} user stories that take <i>The Names We Keep</i> from the M0 engine gate on an Iris Xe laptop to every mission scripted and a release build. Every story has measurable acceptance criteria, a three-point estimate and stated headroom.</p>
<p>Built from docs/backlog by tools/render-backlog.js, which checks every story against the story map, the template and the requirement IDs. Version 1, 10 December 2026. An unofficial fan concept, not affiliated with or endorsed by Rockstar Games.</p>
</div>
<div class="figs">
<div><b>${totals.n}</b><span>user stories, each traced to requirements</span></div>
<div><b>${totals.depts}</b><span>departments, each with its own agent</span></div>
<div><b>${fmtN(totals.mid)}</b><span>engineer-weeks likely (${fmtN(totals.lo)} to ${fmtN(totals.hi)})</span></div>
<div><b>${Math.round(words.reduce((a, b) => a + b, 0) / words.length)}</b><span>words per story on average (${Math.min(...words)} to ${Math.max(...words)})</span></div>
</div>
${grid}
</div></header>
<nav class="nav band" aria-label="Sections"><div class="wrap scroll">
<a href="#summary">Summary</a><a href="#the-agent-team">Team</a><a href="#contracts-between-departments">Contracts</a><a href="#milestones">Milestones</a><a href="#stories">Stories</a>${DEPTS.map(d => `<a href="#dept-${slug(d.prefix)}">${esc(d.prefix)}</a>`).join('')}<a href="#story-template">Template</a><a href="#definition-of-ready">Ready and done</a>
</div></nav>
<main>
${['Summary', 'The agent team', 'Contracts between departments', 'Milestones', 'Epics'].map(readmeHtml).join('\n')}
<section class="band" id="stories"><div class="wrap"><h2>User stories</h2><p>Grouped by department in build order. Filter by department or milestone; the links in each story jump to its dependencies and to the stories it unblocks.</p>${filters}</div></section>
${storiesHtml}
${['Story template', 'Estimation', 'Headroom policy', 'Definition of Ready', 'Definition of Done'].map(readmeHtml).join('\n')}
</main>
<footer class="foot band"><div class="wrap">The Names We Keep code backlog. Sources: docs/backlog/README.md and docs/backlog/stories. Jira import: docs/BACKLOG.csv. Not affiliated with or endorsed by Rockstar Games.</div></footer>
<script>
{
const btns=[...document.querySelectorAll('.f')];
const stories=[...document.querySelectorAll('.story')];
const depts=[...document.querySelectorAll('.dept')];
const count=document.getElementById('count');
const apply=()=>{
 const on=k=>btns.filter(b=>b.dataset.k===k&&b.getAttribute('aria-pressed')==='true').map(b=>b.dataset.v);
 const d=on('dept'),m=on('ms');let n=0;
 stories.forEach(s=>{const ok=(!d.length||d.includes(s.dataset.dept))&&(!m.length||m.includes(s.dataset.ms));s.classList.toggle('hidden',!ok);if(ok)n++});
 depts.forEach(x=>x.classList.toggle('hidden',!x.querySelector('.story:not(.hidden)')));
 count.textContent='Showing '+n+' of '+stories.length;
};
btns.forEach(b=>b.addEventListener('click',()=>{b.setAttribute('aria-pressed',b.getAttribute('aria-pressed')==='true'?'false':'true');apply()}));
document.getElementById('clear').addEventListener('click',()=>{btns.forEach(b=>b.setAttribute('aria-pressed','false'));apply()});
apply();
}
</script>
</body>
</html>
`;

// ---------- CSV for Jira ----------
const q = v => `"${String(v).replace(/"/g, '""')}"`;
const csvHead = ['Issue ID', 'Summary', 'Issue Type', 'Epic', 'Component', 'Fix Version', 'Priority', 'Estimate Low (eng-weeks)', 'Estimate Likely (eng-weeks)', 'Estimate High (eng-weeks)', 'Depends On', 'Traces To', 'Missions', 'Description'];
const csv = [csvHead.map(q).join(',')].concat(all.map(s => [
  s.id, `${s.id}: ${s.title}`, 'Story', `${s.epic} ${EPICS.get(s.epic) || ''}`.trim(), deptName(s.deptAgent), s.ms, s.prio, s.est.lo, s.est.mid, s.est.hi,
  s.deps.join(' '), s.fields['Traces to'], s.fields.Missions,
  SECTIONS.map(k => `${k}.\n${s.sections[k]}`).join('\n\n'),
].map(q).join(','))).join('\r\n') + '\r\n';

fs.writeFileSync(OUT_HTML, page);
fs.writeFileSync(OUT_CSV, csv);
console.log(`render-backlog: ${totals.n} stories in ${totals.depts} departments; ${fmtN(totals.mid)} engineer-weeks likely (${fmtN(totals.lo)} to ${fmtN(totals.hi)}); words per story ${Math.min(...words)} to ${Math.max(...words)}.`);
console.log(`Wrote ${path.relative(root, OUT_HTML)} and ${path.relative(root, OUT_CSV)}.`);
if (warnings.length) console.log('Warnings:\n' + warnings.map(e => '  ' + e).join('\n'));
