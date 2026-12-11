// Renders docs/CHARACTER_PIPELINE_REQUIREMENTS.md as the published page
// docs/CHARACTER_PIPELINE_REQUIREMENTS.html (https://claude.ai/artifact/VQQtRu9qY69k9RVHwFdM1X).
// Usage, from any folder: node tools/render_pipeline.js [in.md] [out.html]
// Needs Node.js only, no packages. The header figures and the mission-by-system chart are
// derived from the Markdown tables. After running it, republish the HTML artifact.
const fs = require('fs');
const path = require('path');
const docs = path.join(__dirname, '..', 'docs');
const src = process.argv[2] || path.join(docs, 'CHARACTER_PIPELINE_REQUIREMENTS.md');
const out = process.argv[3] || path.join(docs, 'CHARACTER_PIPELINE_REQUIREMENTS.html');
const md = fs.readFileSync(src, 'utf8').replace(/\r/g, '');
const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const inline = s => {
  const codes = [];
  s = esc(s).replace(/`([^`]+)`/g, (_, c) => { codes.push(c); return `\u0000${codes.length - 1}\u0000`; });
  s = s.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
  s = s.replace(/(^|[\s(])\*([^*\s][^*]*)\*/g, '$1<em>$2</em>');
  return s.replace(/\u0000(\d+)\u0000/g, (_, i) => `<code>${codes[i]}</code>`);
};
const slug = s => s.toLowerCase().replace(/&amp;|&/g, '').replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
const isId = t => /^(D-CH-\d+|[A-Z]{3}-\d+|T\d+|P0\d|C\d_0\d|E0\d)$/.test(t.trim());
const lines = md.split('\n');
let html = '', para = [], list = null, title = '', nav = [], inSection = false;
const ensure = () => { if (!inSection) { nav.push(['about', 'About']); html += `<section id="about" class="band"><div class="wrap"><h2>About this document</h2>\n`; inSection = true; } };
const flushPara = () => { if (para.length) { ensure(); html += `<p>${inline(para.join(' '))}</p>\n`; para = []; } };
const flushList = () => { if (list) { ensure(); html += `<${list.t}>${list.items.map(i => `<li>${inline(i)}</li>`).join('')}</${list.t}>\n`; list = null; } };
const flush = () => { flushPara(); flushList(); };
const tables = {};
let curSec = '';
for (let i = 0; i < lines.length; i++) {
  const l = lines[i];
  if (/^```/.test(l)) {
    flush(); ensure();
    const buf = [];
    i++;
    while (i < lines.length && !/^```/.test(lines[i])) { buf.push(lines[i]); i++; }
    html += `<pre><code>${esc(buf.join('\n'))}</code></pre>\n`;
    continue;
  }
  if (/^---\s*$/.test(l)) { flush(); continue; }
  if (/^# /.test(l)) { flush(); title = l.slice(2).trim(); continue; }
  if (/^## /.test(l)) {
    flush();
    const t = l.slice(3).trim().replace(/^\d+\.\s*/, '');
    const id = slug(t);
    curSec = id;
    nav.push([id, t.replace(/:.*/, '')]);
    if (inSection) html += '</div></section>\n';
    html += `<section id="${id}" class="band"><div class="wrap"><h2>${inline(t)}</h2>\n`;
    inSection = true;
    continue;
  }
  if (/^### /.test(l)) { flush(); ensure(); html += `<h3>${inline(l.slice(4).trim().replace(/^\d+(\.\d+)*\s+/, ''))}</h3>\n`; continue; }
  if (/^\|/.test(l)) {
    flush(); ensure();
    const rows = [];
    while (i < lines.length && /^\|/.test(lines[i])) { rows.push(lines[i]); i++; }
    i--;
    const cells = r => r.trim().replace(/^\||\|$/g, '').split('|').map(c => c.trim());
    const head = cells(rows[0]);
    const body = rows.slice(2).map(cells);
    (tables[curSec] = tables[curSec] || []).push({ head, body });
    html += `<div class="tw"><table class="${head.length >= 5 ? 'wide' : 'stack'}"><thead><tr>${head.map(h => `<th>${inline(h)}</th>`).join('')}</tr></thead><tbody>${body.map(r => `<tr>${r.map((c, k) => `<td data-l="${esc(head[k] || '')}"${isId(c) ? ' class="id"' : ''}><span>${inline(c)}</span></td>`).join('')}</tr>`).join('')}</tbody></table></div>\n`;
    continue;
  }
  const ul = l.match(/^- (.*)/), ol = l.match(/^\d+\. (.*)/);
  if (ul || ol) {
    flushPara();
    const t = ul ? 'ul' : 'ol';
    if (!list || list.t !== t) { flushList(); list = { t, items: [] }; }
    list.items.push((ul || ol)[1]);
    continue;
  }
  if (/^\s*$/.test(l)) { flush(); continue; }
  flushList();
  if (/^\*\*[^*]+:\*\*/.test(l)) flushPara();
  para.push(l.trim());
}
flush();
if (inSection) html += '</div></section>\n';

// Figures derived from the document itself.
const reqIds = [...new Set((md.match(/^\| (RIG|CLO|CAP|INT|INP|PHY|DLG|CIN|HRS)-\d+ \|/gm) || []).map(s => s.slice(2, -2)))];
const decRows = (md.match(/^\| D-CH-\d+ \|.*$/gm) || []);
const proposed = decRows.filter(r => /\| \*Proposed\*/.test(r)).length;
const tests = (md.match(/^\| T\d+ \|/gm) || []).length;
const count = p => reqIds.filter(id => id.startsWith(p + '-')).length;

// Mission-by-system matrix from the story interaction catalogue.
const cat = (tables['story-interaction-catalogue'] || [])[0];
if (!cat) throw new Error('catalogue table not found');
const missions = cat.body.map(r => ({ id: r[0], sys: r[2].split(',').map(s => s.trim()) }));
const SYS = [['INT', 'Interaction framework'], ['PHY', 'Physical reactions'], ['DLG', 'Conversations'], ['CIN', 'In-engine cinematics'], ['HRS', 'Horses and wagons'], ['CLO', 'Costume and cloth']];
const matrix = `<div class="mx-wrap"><table class="mx" aria-label="Systems each story mission needs">
<thead><tr><th scope="col">System</th>${missions.map(m => `<th scope="col"${m.id === 'P01' ? ' class="hot"' : ''}><a href="#story-interaction-catalogue">${m.id}</a></th>`).join('')}</tr></thead>
<tbody>${SYS.map(([k, name]) => `<tr><th scope="row">${name}<span>${count(k)} requirements</span></th>${missions.map(m => { const on = m.sys.includes(k); return `<td class="${m.id === 'P01' ? 'hot' : ''}">${on ? `<i class="on" title="${m.id}: ${name}"></i>` : '<i></i>'}</td>`; }).join('')}</tr>`).join('')}</tbody></table></div>`;
const p01 = missions.find(m => m.id === 'P01');
const p01n = SYS.filter(([k]) => p01.sys.includes(k)).length;

const page = `<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Character pipeline requirements</title>
<meta name="claude:search" content="Requirements for the character, animation and interaction pipeline of an original Western narrative game: shared rigs and capture, object interactions and paired carrying, physics-driven body reactions, interruptible conversations, seamless in-engine cinematics and a horse system, with decisions, acceptance tests and a first prototype plan. Set in ink, newsprint and card red with a chart of which systems each story mission needs. Also called a technical design document or animation tech spec.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=League+Gothic&family=Newsreader:ital,opsz,wght@0,6..72,400;0,6..72,600;1,6..72,400&display=swap" rel="stylesheet">
<style>
/* VOICE work: a technical requirements document for engineers, animators and designers; exact and scannable
   IDEA a job ticket from Mercy's print shop, matching the visual requirements and interface spec pages
   PICTURE a matrix of the 20 catalogued missions against the six systems they need, P01 marked in card red
   COLOUR newsprint white, ink and card red; ink masthead band shared with the sibling pages
   TYPE League Gothic + Newsreader
   LAYOUT title and conclusion across the top with figures, the matrix full width beneath; phone: stacked, matrix scrolls sideways */
:root{color-scheme:light dark;--bg:light-dark(#fbfaf7,#14120f);--ink:light-dark(#1a1714,#ece7dd);--mute:light-dark(#5b544b,#aaa296);--hair:light-dark(#dcd6cb,#38332c);--panel:light-dark(#f2efe9,#1c1915);--red:light-dark(#b3192b,#f2695e);--band:#171410;--bink:#efe9de;--bmute:#b5ad9f;--bred:#f2695e;--disp:"League Gothic","Arial Narrow",sans-serif;--text:"Newsreader",Georgia,serif}
:root[data-theme=light]{color-scheme:light}
:root[data-theme=dark]{color-scheme:dark}
*{box-sizing:border-box;min-width:0}
html{scroll-padding-top:64px}
body{margin:0;background:var(--bg);color:var(--ink);font:17px/1.6 var(--text);font-variant-numeric:lining-nums;overflow-x:clip}
a{color:inherit;text-underline-offset:3px}
a:hover{color:var(--red)}
:focus-visible{outline:2px solid var(--red);outline-offset:2px}
.wrap{max-width:1240px;margin:0 auto}
.band{padding-block:clamp(26px,3.5vw,52px);padding-left:max(5vw,16px,env(safe-area-inset-left,0px));padding-right:max(5vw,16px,env(safe-area-inset-right,0px))}
.mast{background:var(--band);color:var(--bink)}
.top{display:grid;grid-template-columns:minmax(0,1.15fr) minmax(0,1fr);gap:18px 48px;align-items:end}
.mast h1{font:400 clamp(52px,7.4vw,100px)/1 var(--disp);margin:0;letter-spacing:.005em;text-wrap:balance}
.lede{margin:0;font-size:clamp(18px,1.6vw,20px);line-height:1.5}
.sub{color:var(--bmute);font-size:15px;margin:12px 0 0}
.figs{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:12px;margin-top:18px;border-top:1px solid #4a433a;padding-top:14px}
.figs b{display:block;font:400 42px/1 var(--disp)}
.figs span{display:block;font-size:13px;line-height:1.3;color:var(--bmute)}
.mx-wrap{overflow-x:auto;margin-top:clamp(26px,3vw,40px)}
.mx{border-collapse:collapse;width:100%;min-width:900px;font-size:13px}
.mx th,.mx td{border:0;padding:0}
.mx thead th{font:400 17px/1 var(--disp);color:var(--bmute);text-align:center;padding:0 0 10px;white-space:nowrap}
.mx thead th:first-child{text-align:left}
.mx thead th:not(:first-child){min-width:48px;padding:0 3px 10px}
.mx thead a{text-decoration:none}
.mx tbody th{text-align:left;font:600 15px/1.2 var(--text);color:var(--bink);padding:9px 18px 9px 0;white-space:nowrap;border-top:1px solid #3a342d}
.mx tbody th span{display:block;font-weight:400;font-size:13px;color:var(--bmute)}
.mx td{text-align:center;border-top:1px solid #3a342d}
.mx i{display:inline-block;width:12px;height:12px;border-radius:50%;border:1px solid #4a433a}
.mx i.on{width:18px;height:18px;background:var(--bink);border-color:var(--bink)}
.mx .hot{color:var(--bred)}
.mx td.hot{background:rgba(242,105,94,.12)}
.mx td.hot i.on{background:var(--bred);border-color:var(--bred)}
.note{font-size:14px;color:var(--bmute);margin:12px 0 0}
.nav{background:var(--bg);border-bottom:1px solid var(--hair);padding-block:0;z-index:5}
@media(min-width:900px){.nav{position:sticky;top:0}}
.scroll{display:flex;gap:2px;overflow-x:auto;white-space:nowrap}
.scroll a{flex:none;display:inline-flex;align-items:center;min-height:46px;padding:0 10px;text-decoration:none;font:400 20px/1 var(--disp)}
section:nth-of-type(even){background:var(--panel)}
section h2{font:400 clamp(38px,4.4vw,50px)/1.03 var(--disp);margin:0 0 20px;border-top:5px solid var(--ink);padding-top:14px;position:relative;text-wrap:balance}
section h2::before{content:"";position:absolute;left:0;right:0;top:3px;border-top:1px solid var(--ink)}
h3{font-size:21px;font-weight:600;margin:30px 0 8px}
p,ul,ol{max-width:78ch}
p{margin:0 0 12px}
li{margin-bottom:6px}
code{font-size:.9em;background:var(--panel);padding:1px 5px;border-radius:2px;overflow-wrap:anywhere}
section:nth-of-type(even) code{background:var(--bg)}
pre{overflow-x:auto;background:var(--panel);padding:14px 16px;font-size:14px;line-height:1.5;border-left:3px solid var(--red);max-width:78ch}
section:nth-of-type(even) pre{background:var(--bg)}
pre code{background:none;padding:0;overflow-wrap:normal}
.tw{overflow-x:auto;margin:6px 0 20px}
table{width:100%;border-collapse:collapse;font-size:15.5px}
table.wide{min-width:760px}
th{text-align:left;font-weight:600;font-size:14px;color:var(--mute);border-bottom:2px solid var(--ink);padding:8px 10px;vertical-align:bottom}
td{border-bottom:1px solid var(--hair);padding:9px 10px;vertical-align:top}
td:first-child{font-weight:600}
td.id{white-space:nowrap}
.foot{background:var(--band);color:var(--bmute);font-size:15px}
.foot a{color:var(--bink)}
@media(max-width:900px){.top{grid-template-columns:minmax(0,1fr)}}
@media(max-width:600px){.figs{grid-template-columns:repeat(2,minmax(0,1fr))}table{font-size:14px}th,td{padding:6px 4px}.stack thead{display:none}.stack tr{display:grid;padding-block:10px;border-bottom:1px solid var(--hair)}.stack td{display:grid;grid-template-columns:7.5em minmax(0,1fr);gap:10px;border:0;padding:3px 0}.stack td::before{content:attr(data-l);font-weight:600;color:var(--mute);font-size:13px}}
</style>
</head>
<body>
<header class="mast band"><div class="wrap">
 <div class="top">
  <div>
   <h1>Character, animation and interaction pipeline</h1>
   <p class="sub">The Names We Keep, requirements version 1, 9 December 2026. Rendered from docs/CHARACTER_PIPELINE_REQUIREMENTS.md. An unofficial fan concept.</p>
  </div>
  <div>
   <p class="lede">The story turns on what people do with their hands, not on gunfights. So characters and horses share one skeleton standard, one capture pipeline and one budget, and five systems sit on top. The first build is P01: one table, one door, two people carrying it, and a conversation that survives being interrupted.</p>
   <div class="figs">
    <div><b>${reqIds.length}</b><span>requirements, each with a test</span></div>
    <div><b>${decRows.length}</b><span>decisions, ${decRows.length - proposed} settled</span></div>
    <div><b>${tests}</b><span>pass tests for the P01 prototype</span></div>
    <div><b>${missions.length}</b><span>story missions mapped to systems</span></div>
   </div>
  </div>
 </div>
 ${matrix}
 <p class="note">Which systems each catalogued mission needs. P01, the first prototype, exercises ${p01n} of the ${SYS.length}; horses and cloth come in with the P02 and C5_04 prototypes.</p>
</div></header>
<nav class="nav band" aria-label="Sections"><div class="wrap scroll">${nav.map(n => `<a href="#${n[0]}">${inline(n[1])}</a>`).join('')}</div></nav>
<main>
${html}</main>
<footer class="foot band"><div class="wrap">Companion pages: <a href="https://claude.ai/artifact/GCYMcfLgNPygDz6VxQVscT">visual requirements</a> and <a href="https://claude.ai/artifact/8utPByYRVQXKrXebTYdvwZ">interface spec</a>. Decisions are also recorded in AGENTS.md. Not affiliated with or endorsed by Rockstar Games.</div></footer>
</body>
</html>
`;
fs.writeFileSync(out, page);
console.log(JSON.stringify({ sections: nav.length, requirements: reqIds.length, decisions: decRows.length, proposed, tests, missions: missions.length, p01Systems: p01n, bytes: page.length }));
