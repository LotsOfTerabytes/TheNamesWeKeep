// Renders DESIGN.md (the interface spec) into docs/DESIGN.html.
// Usage, from anywhere: node tools/render-design.js [source.md] [out.html]
// With no arguments it reads DESIGN.md and writes docs/DESIGN.html in this project.
// Needs Node.js only, no packages. It handles the Markdown subset DESIGN.md uses:
// headings, paragraphs, lists, tables, block quotes, bold, italic and inline code.
// After running it, republish the interface spec artifact so the published page matches.
const fs = require('fs');
const path = require('path');
const root = path.resolve(__dirname, '..');
const src = process.argv[2] || path.join(root, 'DESIGN.md');
const out = process.argv[3] || path.join(root, 'docs', 'DESIGN.html');
const md = fs.readFileSync(src, 'utf8').replace(/\r/g, '');
const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const inline = s => {
  s = esc(s);
  s = s.replace(/`([^`]+)`/g, '<code>$1</code>');
  s = s.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
  s = s.replace(/(^|[\s(])\*([^*\s][^*]*)\*/g, '$1<em>$2</em>');
  s = s.replace(/#([0-9A-Fa-f]{6})\b/g, '<span class="hex"><i style="background:#$1"></i>#$1</span>');
  return s;
};
const slug = s => s.toLowerCase().replace(/&amp;|&/g, '').replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
const lines = md.split('\n');
let html = '', para = [], list = null, title = '', nav = [];
let inSection = false;
const ensure = () => { if (!inSection) { nav.push(['about', 'About this spec']); html += `<section id="about" class="band"><div class="wrap"><h2>About this spec</h2>\n`; inSection = true; } };
const flushPara = () => { if (para.length) { ensure(); html += `<p>${inline(para.join(' '))}</p>\n`; para = []; } };
const flushList = () => { if (list) { ensure(); html += `<${list.t}>${list.items.map(i => `<li>${inline(i)}</li>`).join('')}</${list.t}>\n`; list = null; } };
const flush = () => { flushPara(); flushList(); };
for (let i = 0; i < lines.length; i++) {
  const l = lines[i];
  if (/^---\s*$/.test(l)) { flush(); continue; }
  if (/^# /.test(l)) { flush(); title = l.slice(2).trim(); continue; }
  if (/^## /.test(l)) {
    flush();
    const t = l.slice(3).trim().replace(/^\d+\.\s*/, '');
    const id = slug(t);
    nav.push([id, t]);
    if (inSection) html += '</div></section>\n';
    html += `<section id="${id}" class="band"><div class="wrap"><h2>${inline(t)}</h2>\n`;
    inSection = true;
    continue;
  }
  if (/^### /.test(l)) { flush(); ensure(); html += `<h3>${inline(l.slice(4).trim())}</h3>\n`; continue; }
  if (/^> /.test(l)) { flush(); ensure(); html += `<blockquote>${inline(l.slice(2))}</blockquote>\n`; continue; }
  if (/^\|/.test(l)) {
    flush();
    const rows = [];
    while (i < lines.length && /^\|/.test(lines[i])) { rows.push(lines[i]); i++; }
    i--;
    const cells = r => r.trim().replace(/^\||\|$/g, '').split('|').map(c => c.trim());
    const head = cells(rows[0]);
    const body = rows.slice(2).map(cells);
    const wide = head.length >= 5;
    ensure();
    html += `<div class="tw"><table class="${wide ? 'wide' : 'stack'}"><thead><tr>${head.map(h => `<th>${inline(h)}</th>`).join('')}</tr></thead><tbody>${body.map(r => `<tr>${r.map((c, k) => `<td data-l="${esc(head[k] || '')}"><span>${inline(c)}</span></td>`).join('')}</tr>`).join('')}</tbody></table></div>\n`;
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

const SW = [['#F3EFE6', '#0E0C0A', 'UI ink', 'Text in play'], ['#0E0C0A', '#F3EFE6', 'Scrim', 'Behind text, 72–74%'], ['#F3F1EC', '#1A1714', 'Paper', 'Documents, journals'], ['#1A1714', '#F3F1EC', 'Ink', 'Text on paper'], ['#B3192B', '#FFFFFF', 'Card red', 'Focus and selection'], ['#F0702A', '#0E0C0A', 'Ember', 'Fire warnings only'], ['#2F3632', '#E9E7DF', 'Slate', 'Mercy’s slate'], ['#1F2A38', '#B8923A', 'Meridian', 'Company papers']];

const page = `<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Names We Keep interface spec</title>
<meta name="claude:search" content="The interface design system for an original Western narrative game set in 1903: colour tokens with contrast ratios, type scale, HUD and paper components, button and key symbols for a PlayStation 4 gamepad and keyboard, laptop screen layout, elevation, do's and don'ts, resolution scaling and ready-to-use build prompts. Set in ink, newsprint and card red with large colour swatches. Also called a design tokens sheet, UI style guide or DESIGN.md.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=League+Gothic&family=Newsreader:ital,opsz,wght@0,6..72,400;0,6..72,600;1,6..72,400&family=Old+Standard+TT:ital,wght@0,400;0,700;1,400&display=swap" rel="stylesheet">
<style>
/* VOICE work: a token-level reference for interface builders; exact, dense, scannable
   IDEA a printer's colour and type specimen sheet from Mercy's press
   PICTURE the core palette as tall ink swatches with the three typefaces set beneath them
   COLOUR newsprint white, ink and card red; ink masthead band, same as the visual requirements page
   TYPE League Gothic + Newsreader; Old Standard TT for the print specimen
   LAYOUT title across the top, swatch strip full width, type specimens in three columns; phone: stacked */
:root{color-scheme:light dark;--bg:light-dark(#fbfaf7,#14120f);--ink:light-dark(#1a1714,#ece7dd);--mute:light-dark(#5b544b,#aaa296);--hair:light-dark(#dcd6cb,#38332c);--panel:light-dark(#f2efe9,#1c1915);--red:light-dark(#b3192b,#f2695e);--band:#171410;--bink:#efe9de;--bmute:#b5ad9f;--disp:"League Gothic","Arial Narrow",sans-serif;--text:"Newsreader",Georgia,serif;--print:"Old Standard TT",Georgia,serif}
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
.mast h1{font:400 clamp(60px,9vw,118px)/1 var(--disp);margin:0;letter-spacing:.005em;text-wrap:balance}
.lede{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:12px 48px;margin-top:14px;align-items:end}
.lede p{margin:0;color:var(--bmute);font-size:16px}
.lede p:first-child{color:var(--bink);font-size:clamp(18px,1.6vw,20px)}
.sw{display:grid;grid-template-columns:repeat(8,minmax(0,1fr));gap:4px;margin-top:clamp(24px,3vw,40px)}
.sw div{height:clamp(120px,14vw,176px);display:flex;flex-direction:column;justify-content:flex-end;padding:10px;font-size:13px;line-height:1.3;border:1px solid #3a342d}
.sw b{font:400 24px/1 var(--disp);display:block;margin-bottom:4px}
.spec{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:20px 36px;margin-top:26px;border-top:1px solid #4a433a;padding-top:18px}
.spec span{display:block;font-size:13px;color:var(--bmute);margin-top:6px}
.s1{font:400 52px/1 var(--disp)}
.s2{font:400 26px/1.3 var(--text)}
.s3{font:400 26px/1.3 var(--print)}
.nav{background:var(--bg);border-bottom:1px solid var(--hair);padding-block:0;z-index:5}
@media(min-width:900px){.nav{position:sticky;top:0}}
.scroll{display:flex;gap:2px;overflow-x:auto;white-space:nowrap}
.scroll a{flex:none;display:inline-flex;align-items:center;min-height:46px;padding:0 10px;text-decoration:none;font:400 20px/1 var(--disp)}
section:nth-of-type(even){background:var(--panel)}
section h2{font:400 clamp(38px,4.4vw,50px)/1.03 var(--disp);margin:0 0 20px;border-top:5px solid var(--ink);padding-top:14px;position:relative;text-wrap:balance}
section h2::before{content:"";position:absolute;left:0;right:0;top:3px;border-top:1px solid var(--ink)}
h3{font-size:21px;font-weight:600;margin:28px 0 8px}
p,ul,ol{max-width:78ch}
p{margin:0 0 12px}
li{margin-bottom:6px}
blockquote{margin:0 0 14px;border-left:3px solid var(--red);padding:2px 0 2px 16px;font-style:italic;max-width:78ch}
code{font-size:.92em;background:var(--panel);padding:1px 5px;border-radius:2px;overflow-wrap:anywhere}
.tw{overflow-x:auto;margin:6px 0 18px}
table{width:100%;border-collapse:collapse;font-size:15.5px}
table.wide{min-width:760px}
th{text-align:left;font-weight:600;font-size:14px;color:var(--mute);border-bottom:2px solid var(--ink);padding:8px 10px;vertical-align:bottom}
td{border-bottom:1px solid var(--hair);padding:9px 10px;vertical-align:top}
td:first-child{font-weight:600}
.hex{display:inline-flex;align-items:center;gap:5px;white-space:nowrap;font-variant-numeric:tabular-nums}
.hex i{width:14px;height:14px;border:1px solid var(--hair);display:inline-block;flex:none}
.foot{background:var(--band);color:var(--bmute);font-size:15px}
.foot a{color:var(--bink)}
@media(max-width:900px){.sw{grid-template-columns:repeat(4,minmax(0,1fr))}.spec{grid-template-columns:minmax(0,1fr)}}
@media(max-width:720px){.lede{grid-template-columns:minmax(0,1fr)}}
@media(max-width:600px){.sw{grid-template-columns:repeat(2,minmax(0,1fr))}.sw div{height:104px}table{font-size:14px}th,td{padding:6px 4px}.stack thead{display:none}.stack tr{display:grid;padding-block:10px;border-bottom:1px solid var(--hair)}.stack td{display:grid;grid-template-columns:7.5em minmax(0,1fr);gap:10px;border:0;padding:3px 0}.stack td::before{content:attr(data-l);font-weight:600;color:var(--mute);font-size:13px}}
</style>
</head>
<body>
<header class="mast band"><div class="wrap">
 <h1>The Names We Keep interface spec</h1>
 <div class="lede">
  <p>Every colour, type size, component state, input symbol and screen anchor for the game’s interface, set for a 15.6-inch 1080p Windows laptop at about 60 cm, played with a PS4 DualShock 4 or keyboard and mouse. The play screen stays nearly empty; everything else is paper.</p>
  <p>Published from DESIGN.md. Art, world and mission requirements are on the <a href="https://claude.ai/artifact/GCYMcfLgNPygDz6VxQVscT">visual requirements page</a>. An unofficial fan concept.</p>
 </div>
 <div class="sw" role="list" aria-label="Core palette">${SW.map(s => `<div role="listitem" style="background:${s[0]};color:${s[1]}"><b>${s[2]}</b>${s[0]}<br>${s[3]}</div>`).join('')}</div>
 <div class="spec">
  <div><div class="s1">Lift the bar</div><span>League Gothic: prompts, objectives, titles, speaker names</span></div>
  <div><div class="s2">The east side is holding.</div><span>Newsreader: subtitles, menus, journals on screen</span></div>
  <div><div class="s3">Notice to the residents of Mercy</div><span>Old Standard TT: everything printed inside the world</span></div>
 </div>
</div></header>
<nav class="nav band" aria-label="Sections"><div class="wrap scroll">${nav.map(n => `<a href="#${n[0]}">${inline(n[1]).replace(/ &amp; .*/, '')}</a>`).join('')}</div></nav>
<main>
${html}</main>
<footer class="foot band"><div class="wrap">The Names We Keep interface spec, version 1. Source file: DESIGN.md, built from docs/STORY_BIBLE.md. Not affiliated with or endorsed by Rockstar Games.</div></footer>
</body>
</html>
`;
fs.writeFileSync(out, page);
console.log('sections:', nav.length, 'bytes:', page.length);
