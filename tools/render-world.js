// Renders docs/WORLD_STREAMING_ARCHITECTURE.md to docs/WORLD_STREAMING_ARCHITECTURE.html.
// Node.js only, no packages, no arguments; runs from any folder and rebuilds the page byte for byte.
// The layer timeline takes its tile colours from docs/VISUAL_REQUIREMENTS.html.
const fs = require('fs');
const path = require('path');
const DOCS = path.join(__dirname, '..', 'docs');
const src = path.join(DOCS, 'WORLD_STREAMING_ARCHITECTURE.md');
const vis = path.join(DOCS, 'VISUAL_REQUIREMENTS.html');
const out = path.join(DOCS, 'WORLD_STREAMING_ARCHITECTURE.html');
const md = fs.readFileSync(src, 'utf8').replace(/\r/g, '');
const visHtml = fs.readFileSync(vis, 'utf8');

const VIS_URL = 'https://claude.ai/artifact/GCYMcfLgNPygDz6VxQVscT';
const SPEC_URL = 'https://claude.ai/artifact/8utPByYRVQXKrXebTYdvwZ';
const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const linkTarget = u => {
  if (/VISUAL_REQUIREMENTS\.html$/.test(u)) return VIS_URL;
  if (/DESIGN\.md$/.test(u)) return SPEC_URL;
  if (/^(https?:|#)/.test(u)) return u;
  return null; // unpublished repo file: plain text
};
const inline = s => {
  s = esc(s);
  s = s.replace(/\[([^\]]+)\]\(([^)\s]+)\)/g, (m, t, u) => { const h = linkTarget(u); return h ? `<a href="${h}">${t}</a>` : `<code>${t}</code>`; });
  s = s.replace(/`([^`]+)`/g, '<code>$1</code>');
  s = s.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
  s = s.replace(/(^|[\s(])\*([^*\s][^*]*)\*/g, '$1<em>$2</em>');
  s = s.replace(/(^|[\s(>])#([0-9A-Fa-f]{6})\b/g, '$1<span class="hex"><i style="background:#$2"></i>#$2</span>');
  return s;
};
const slug = s => s.toLowerCase().replace(/&amp;|&/g, '').replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
const navLabel = t => t.replace(/\s*[:(].*$/, '').replace(/ that shaped this design/, '');

const lines = md.split('\n');
let html = '', para = [], list = null, nav = [], inSection = false;
const ensure = () => { if (!inSection) { nav.push(['about', 'About']); html += `<section id="about" class="band"><div class="wrap"><h2>About this document</h2>\n`; inSection = true; } };
const flushPara = () => { if (para.length) { ensure(); html += `<p>${inline(para.join(' '))}</p>\n`; para = []; } };
const flushList = () => { if (list) { ensure(); html += `<${list.t}>${list.items.map(i => `<li>${inline(i)}</li>`).join('')}</${list.t}>\n`; list = null; } };
const flush = () => { flushPara(); flushList(); };
for (let i = 0; i < lines.length; i++) {
  const l = lines[i];
  if (/^```/.test(l)) {
    flush(); ensure();
    const lang = l.slice(3).trim(); const body = [];
    i++; while (i < lines.length && !/^```/.test(lines[i])) { body.push(lines[i]); i++; }
    html += lang === 'mermaid' ? '<!--DIAGRAM-->\n' : `<pre><code>${esc(body.join('\n'))}</code></pre>\n`;
    continue;
  }
  if (/^---\s*$/.test(l)) { flush(); continue; }
  if (/^# /.test(l)) { flush(); continue; }
  if (/^## /.test(l)) {
    flush();
    const t = l.slice(3).trim();
    const id = slug(t);
    nav.push([id, navLabel(t)]);
    if (inSection) html += '</div></section>\n';
    html += `<section id="${id}" class="band"><div class="wrap"><h2>${inline(t)}</h2>\n`;
    inSection = true;
    continue;
  }
  if (/^#### /.test(l)) { flush(); ensure(); html += `<h4>${inline(l.slice(5).trim())}</h4>\n`; continue; }
  if (/^### /.test(l)) { flush(); ensure(); const t = l.slice(4).trim().replace(/^\d+\.\s*/, ''); html += `<h3 id="${slug(t)}">${inline(t)}</h3>\n`; continue; }
  if (/^> /.test(l)) { flush(); ensure(); html += `<blockquote>${inline(l.slice(2))}</blockquote>\n`; continue; }
  if (/^\|/.test(l)) {
    flush(); ensure();
    const rows = [];
    while (i < lines.length && /^\|/.test(lines[i])) { rows.push(lines[i]); i++; }
    i--;
    const cells = r => r.trim().replace(/^\||\|$/g, '').split('|').map(c => c.trim());
    const head = cells(rows[0]), body = rows.slice(2).map(cells);
    const wide = head.length >= 5;
    html += `<div class="tw"><table class="${wide ? 'wide' : 'stack'}"><thead><tr>${head.map(h => `<th>${inline(h)}</th>`).join('')}</tr></thead><tbody>${body.map(r => `<tr>${r.map((c, k) => `<td data-l="${esc(head[k] || '')}"><span>${inline(c)}</span></td>`).join('')}</tr>`).join('')}</tbody></table></div>\n`;
    continue;
  }
  const ul = l.match(/^\s*- (.*)/), ol = l.match(/^\d+\. (.*)/);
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

// System diagram (replaces the Mermaid block)
const B = {
  A: [10, 30, 220, "Story state", "beat, facts, outcomes, date"],
  B: [10, 130, 220, "Clock and solar model", "game time, sun and moon"],
  F: [10, 230, 220, "Weather Controller", "climate tables, accumulation"],
  C: [10, 330, 220, "Mission locks", "clock, weather, override"],
  D: [300, 10, 240, "World State Director", "resolves span layers"],
  E: [300, 100, 240, "Season Controller", "season from story date"],
  I: [300, 190, 240, "Atmosphere Director", "the one lighting system"],
  G: [300, 330, 240, "Fire System", "burn zones, timeline"],
  H: [610, 10, 260, "Data layers and variants", "tiers 2, 2s, 3 and M"],
  S: [610, 110, 260, "Sun, sky, clouds, fog", "exposure and grade"],
  J: [610, 230, 260, "Precipitation", "rain, snow, wetness, tracks"],
  K: [610, 330, 260, "Fire light and smoke", "local lights, Niagara, volumes"],
  L: [912, 200, 165, "Flash Governor", "BT.1702 limits"],
};
const BH = 54;
const edges = [["A","D","r","l"],["A","E","r","l"],["E","I","b","t"],["E","H","r","l"],["D","H","r","l"],["B","I","r","l"],["F","I","r","l"],["C","F","t","b"],["C","I","r","l"],["F","J","r","l"],["G","K","r","l"],["I","S","r","l"],["S","L","r","l"],["J","L","r","l"],["K","L","r","l"]];
const mid = (k, side) => { const b = B[k]; return side === "r" ? [b[0] + b[2], b[1] + BH / 2] : side === "l" ? [b[0], b[1] + BH / 2] : side === "t" ? [b[0] + b[2] / 2, b[1]] : [b[0] + b[2] / 2, b[1] + BH]; };
const edgePath = ([a, b, s1, s2]) => { const [x1, y1] = mid(a, s1), [x2, y2] = mid(b, s2); if (s1 === "r") { const mx = (x1 + x2) / 2; return `M${x1} ${y1}C${mx} ${y1} ${mx} ${y2} ${x2 - 2} ${y2}`; } return `M${x1} ${y1}L${x2} ${y2 + (s2 === "b" ? 2 : -2)}`; };
const diag = `<figure class="diag"><div class="dscroll"><svg viewBox="0 0 1120 400" role="img" aria-label="System diagram: story state, clock and mission locks feed the directors, which drive layers, lighting, precipitation and fire; everything passes the Flash Governor to the frame">
<defs><marker id="ah" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0 0L10 5L0 10Z" class="ahd"/></marker></defs>
${edges.map(e => `<path class="edge" d="${edgePath(e)}" marker-end="url(#ah)"/>`).join('')}
<path class="edge" d="M1075 ${B.L[1] + BH / 2}H1112" marker-end="url(#ah)"/>
${Object.entries(B).map(([k, b]) => `<g class="node${k === 'A' ? ' own' : ''}"><rect x="${b[0]}" y="${b[1]}" width="${b[2]}" height="${BH}" rx="3"/><text x="${b[0] + 12}" y="${b[1] + 23}" class="nt">${b[3]}</text><text x="${b[0] + 12}" y="${b[1] + 43}" class="ns">${b[4]}</text></g>`).join('')}
<text x="1112" y="${B.L[1] + BH / 2 + 22}" text-anchor="end" class="ns">frame</text>
</svg></div><figcaption>Story state is owned by the world-state system (requirement 1); everything to its right is owned here. Every rendered pixel passes the Flash Governor.</figcaption></figure>`;
html = html.replace('<!--DIAGRAM-->', diag);

// Layer timeline from the catalogue, with colour-script tiles from the visual requirements page
const ORDER = ['P01', 'P02', ...[1, 2, 3, 4, 5, 6].flatMap(c => [1, 2, 3, 4, 5].map(m => `C${c}_0${m}`)), 'E01', 'E02', 'E03', 'E04'];
const col = {};
for (const m of visHtml.matchAll(/id:'([A-Z0-9_]+)'[^}]*?c:\['(#[0-9a-fA-F]{6})','(#[0-9a-fA-F]{6})','(#[0-9a-fA-F]{6})'\]/g)) col[m[1]] = [m[2], m[3], m[4]];
const missing = ORDER.filter(id => !col[id]);
if (missing.length) throw new Error('missing colours: ' + missing.join(','));
const ix = id => id === 'END' ? 36 : ORDER.indexOf(id);
const G = { Build: '#E8B872', Press: '#F2695E', Windows: '#9CC0D8', Slate: '#C9C2B0', Mood: '#A9B6BD', AltSite: '#C98E4E', Road: '#B9893B', Valley: '#8D9B78', Season: '#D8E4EA' };
const LAYERS = [
  ['L_Mercy_Unfinished', 'Build', [['P01', 'C1_04']]],
  ['L_Mercy_PressRoom', 'Press', [['C1_04', 'C5_02']]],
  ['L_Mercy_OldWindows', 'Windows', [['P01', 'C3_05']]],
  ['L_Mercy_NewWindows', 'Windows', [['C3_05', 'C5_02']]],
  ['L_Mercy_Slate', 'Slate', [['C3_03', 'C5_02']]],
  ['L_Mercy_Scarcity', 'Mood', [['C4_01', 'C4_04']]],
  ['L_Mercy_Aftermath', 'Mood', [['C4_04', 'C5_02']]],
  ['L_Mercy_Evacuated', 'Build', [['C5_02', 'E01']]],
  ['L_Mercy_1910_Coop', 'Build', [['E01', 'END']], 'home owned together'],
  ['L_Mercy_1910_Lease', 'Build', [['E01', 'END']], 'home that still costs'],
  ['L_Mercy_1910_Lost', 'Build', [['E01', 'END']], 'home elsewhere'],
  ['L_AltSite_Claims', 'AltSite', [['C3_03', 'C5_02']]],
  ['L_AltSite_Refuge', 'AltSite', [['C5_02', 'E01']]],
  ['L_AltSite_1910_Home', 'AltSite', [['E01', 'END']], 'home elsewhere'],
  ['L_AltSite_1910_Village', 'AltSite', [['E01', 'END']], 'other endings'],
  ['L_Road_EscapeWagon', 'Road', [['C3_05', 'C6_01']]],
  ['L_Valley_1910_Growth', 'Valley', [['E01', 'END']]],
  ['S_Leaf', 'Season', [['P01', 'C5_02'], ['E01', 'END']]],
  ['S_Bare, S_Snowpack', 'Season', [['C5_02', 'C6_01']]],
];
const pct = n => (n / 36 * 100).toFixed(3) + '%';
const CHB = [['Prologue', 0, 2], ['Ch 1', 2, 7], ['Ch 2', 7, 12], ['Ch 3', 12, 17], ['Ch 4', 17, 22], ['Ch 5', 22, 27], ['Ch 6', 27, 32], ['1910', 32, 36]];
const timeline = `<figure class="tlf"><div class="tls"><div class="tl">
${LAYERS.map(([n, g, spans, pred]) => `<div class="lab">${n}${pred ? `<span>${pred}</span>` : ''}</div><div class="trk">${spans.map(([a, b]) => `<i style="left:${pct(ix(a))};width:${pct(ix(b) - ix(a))};background:${G[g]}" title="${n}: [${a}, ${b})"></i>`).join('')}</div>`).join('\n')}
<div class="lab ax">Colour script</div><div class="tiles">${ORDER.map(id => `<i title="${id}" style="background:linear-gradient(${col[id][0]} 0 20%,${col[id][1]} 58%,${col[id][2]})"></i>`).join('')}</div>
<div class="lab"></div><div class="chs">${CHB.map(([t, a, b]) => `<span style="left:${pct(a)};width:${pct(b - a)}">${t}</span>`).join('')}</div>
<div class="ov">${CHB.slice(1).map(c => `<b style="left:${pct(c[1])}"></b>`).join('')}<em style="left:${pct(0.5)}"><span>P01</span></em><em style="left:${pct(20.5)}"><span>C4_04</span></em></div>
</div></div><figcaption>Each bar is a span layer: objects that exist from one mission until another, sometimes only for one ending. The two marked columns are the first deliverable’s states.</figcaption></figure>`;

const page = `<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Names We Keep world architecture</title>
<meta name="claude:search" content="The technical plan and architecture for an original Western game's open world: swappable world layers across the story's 36 missions, one lighting system for time of day, weather and seasons, fire, smoke and snow systems with photosensitivity limits, PC presets and budgets built for an integrated-graphics laptop, a first deliverable and milestones. A layer timeline in ink and lamplight colours opens the page. Also called a technical design document, world streaming plan or engine architecture.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=League+Gothic&family=Newsreader:ital,opsz,wght@0,6..72,400;0,6..72,600;1,6..72,400&display=swap" rel="stylesheet">
<style>
/* VOICE work: a technical design document for engineers and art leads; decisions first, exact, scannable
   IDEA a printer's job book from Mercy: ruled tables and set headings, the same family as the other two pages
   PICTURE a timeline of Mercy's span layers across all 36 missions over the colour-script tiles
   COLOUR newsprint white, ink, card red; ink masthead band; bars in lamplight, sky, ochre and sage
   TYPE League Gothic + Newsreader
   LAYOUT title and conclusion across the top, layer timeline full width beneath; phone: timeline scrolls sideways */
:root{color-scheme:light dark;--bg:light-dark(#fbfaf7,#14120f);--ink:light-dark(#1a1714,#ece7dd);--mute:light-dark(#5b544b,#aaa296);--hair:light-dark(#dcd6cb,#38332c);--panel:light-dark(#f2efe9,#1c1915);--red:light-dark(#b3192b,#f2695e);--band:#171410;--bink:#efe9de;--bmute:#b5ad9f;--disp:"League Gothic","Arial Narrow",sans-serif;--text:"Newsreader",Georgia,serif}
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
.mast h1{font:400 clamp(56px,8.4vw,110px)/1 var(--disp);margin:0;letter-spacing:.005em;text-wrap:balance}
.lede{display:grid;grid-template-columns:minmax(0,1.1fr) minmax(0,1fr);gap:12px 48px;margin-top:14px;align-items:end}
.lede p{margin:0;color:var(--bmute);font-size:16px}
.lede p:first-child{color:var(--bink);font-size:clamp(18px,1.6vw,21px)}
.lede a{color:var(--bink)}
.tlf{margin:clamp(26px,3vw,40px) 0 0}
.tls{overflow-x:auto;overflow-y:hidden;padding-top:22px}
.tl{--lab:270px;position:relative;display:grid;grid-template-columns:var(--lab) minmax(0,1fr);row-gap:4px;min-width:830px}
.lab{font-size:13px;line-height:15px;color:var(--bmute);padding-right:12px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.lab span{color:#8a8276;margin-left:6px}
.trk{position:relative;height:15px;background:rgba(255,255,255,.05)}
.trk i{position:absolute;top:0;bottom:0;border-radius:2px}
.tiles{display:grid;grid-template-columns:repeat(36,minmax(0,1fr));gap:2px;height:48px;margin-top:8px}
.ax{margin-top:8px;align-self:center}
.chs{position:relative;height:22px}
.chs span{position:absolute;top:4px;text-align:center;font:400 17px/1 var(--disp);color:var(--bink)}
.ov{position:absolute;top:0;bottom:22px;left:var(--lab);right:0;pointer-events:none}
.ov b{position:absolute;top:0;bottom:0;border-left:1px solid rgba(255,255,255,.16)}
.ov em{position:absolute;top:-20px;bottom:0;border-left:2px solid #f2695e}
.ov em span{position:absolute;top:0;left:5px;font:600 12px var(--text);color:#f2695e;font-style:normal;white-space:nowrap}
.tlf figcaption,.diag figcaption{font-size:14px;color:var(--bmute);margin-top:10px;max-width:80ch}
.diag figcaption{color:var(--mute)}
.nav{background:var(--bg);border-bottom:1px solid var(--hair);padding-block:0;z-index:5}
@media(min-width:900px){.nav{position:sticky;top:0}}
.scroll{display:flex;gap:2px;overflow-x:auto;white-space:nowrap}
.scroll a{flex:none;display:inline-flex;align-items:center;min-height:46px;padding:0 10px;text-decoration:none;font:400 20px/1 var(--disp)}
section:nth-of-type(even){background:var(--panel)}
section h2{font:400 clamp(38px,4.4vw,50px)/1.03 var(--disp);margin:0 0 20px;border-top:5px solid var(--ink);padding-top:14px;position:relative;text-wrap:balance}
section h2::before{content:"";position:absolute;left:0;right:0;top:3px;border-top:1px solid var(--ink)}
h3{font-size:23px;font-weight:600;margin:34px 0 10px;line-height:1.25}
h4{font-size:18px;font-weight:600;margin:24px 0 8px}
p,ul,ol{max-width:80ch}
p{margin:0 0 12px}
li{margin-bottom:6px}
blockquote{margin:0 0 14px;border-left:3px solid var(--red);padding:2px 0 2px 16px;max-width:80ch}
code{font-size:.9em;background:var(--panel);padding:1px 5px;border-radius:2px;overflow-wrap:anywhere}
section:nth-of-type(even) code{background:var(--bg)}
pre{overflow-x:auto;background:var(--panel);padding:14px}
.tw{overflow-x:auto;margin:6px 0 20px}
table{width:100%;border-collapse:collapse;font-size:15.5px}
table.wide{min-width:780px}
th{text-align:left;font-weight:600;font-size:14px;color:var(--mute);border-bottom:2px solid var(--ink);padding:8px 10px;vertical-align:bottom}
td{border-bottom:1px solid var(--hair);padding:9px 10px;vertical-align:top}
td:first-child{font-weight:600}
.hex{display:inline-flex;align-items:center;gap:5px;white-space:nowrap}
.hex i{width:14px;height:14px;border:1px solid var(--hair);display:inline-block;flex:none}
.diag{margin:10px 0 26px}
.dscroll{overflow-x:auto}
.diag svg{display:block;width:100%;min-width:820px;height:auto}
.node rect{fill:var(--bg);stroke:var(--ink);stroke-width:1.5}
.node.own rect{fill:var(--panel);stroke-dasharray:5 4}
.nt{font:600 16px var(--text);fill:var(--ink)}
.ns{font:13.5px var(--text);fill:var(--mute)}
.edge{fill:none;stroke:var(--mute);stroke-width:1.4}
.ahd{fill:var(--mute)}
.foot{background:var(--band);color:var(--bmute);font-size:15px}
.foot a{color:var(--bink)}
@media(max-width:720px){.lede{grid-template-columns:minmax(0,1fr)}}
@media(max-width:600px){table{font-size:14px}th,td{padding:6px 4px}.stack thead{display:none}.stack tr{display:grid;padding-block:10px;border-bottom:1px solid var(--hair)}.stack td{display:grid;grid-template-columns:7.5em minmax(0,1fr);gap:10px;border:0;padding:3px 0}.stack td::before{content:attr(data-l);font-weight:600;color:var(--mute);font-size:13px}}
</style>
</head>
<body>
<header class="mast band"><div class="wrap">
 <h1>World, light and weather architecture</h1>
 <div class="lede">
  <p>One valley that changes in layers, never copied. One lighting system for time of day, weather and seasons, on every preset. Built first for an Iris Xe laptop at 30 fps. The first proof is Mercy’s yard switching at runtime between P01 and C4_04.</p>
  <p>The Names We Keep, version 2, 10 December 2026: Windows PC only, with the reference laptop as the minimum machine. Companion pages: <a href="${VIS_URL}">visual requirements</a> and <a href="${SPEC_URL}">interface spec</a>. An unofficial fan concept.</p>
 </div>
 ${timeline}
</div></header>
<nav class="nav band" aria-label="Sections"><div class="wrap scroll">${nav.map(n => `<a href="#${n[0]}">${esc(n[1])}</a>`).join('')}</div></nav>
<main>
${html}</main>
<footer class="foot band"><div class="wrap">Published from docs/WORLD_STREAMING_ARCHITECTURE.md. Requirement 3 of the early architecture list. Not affiliated with or endorsed by Rockstar Games.</div></footer>
</body>
</html>
`;
fs.writeFileSync(out, page);
console.log('Wrote', path.relative(process.cwd(), out) || out, '(' + page.length + ' characters)');
