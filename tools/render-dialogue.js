// Renders docs/DIALOGUE_DRAFT.md into docs/DIALOGUE_DRAFT.html, a script-style page
// with a who-speaks-where dot chart derived from the Markdown.
// Usage, from anywhere: node tools/render-dialogue.js [source.md] [out.html] [mapUrl]
// With no arguments it reads docs/DIALOGUE_DRAFT.md and writes docs/DIALOGUE_DRAFT.html
// in this project, linking to the published map design page.
// Needs Node.js only, no packages. Markdown conventions it expects:
//   ## Chapter: Title          a chapter;   ### C2_05 Title   a scene (bible mission ID first)
//   **NAME:** line             a spoken line (name in capitals)
//   *direction*                a whole-line stage direction
//   > **Choice: ...** / > **Variant, ...:** / > **Note:**   boxes; "- " lines inside become options
//   *(fixed line)*             marks a line quoted from the story bible
// After running it, republish the dialogue draft artifact so the published page matches.
const fs = require('fs');
const path = require('path');
const root = path.resolve(__dirname, '..');
const src = process.argv[2] || path.join(root, 'docs', 'DIALOGUE_DRAFT.md');
const out = process.argv[3] || path.join(root, 'docs', 'DIALOGUE_DRAFT.html');
const mapUrl = process.argv[4] || 'https://claude.ai/artifact/27LjLWcXh3rJZ7ckdCAf3z';
const md = fs.readFileSync(src, 'utf8').replace(/\r/g, '');
const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const nameCase = n => { const l = n.toLowerCase(); return l.charAt(0).toUpperCase() + l.slice(1); };
const SP = /\*\*([A-ZÁÉÍÓÚÑ][A-ZÁÉÍÓÚÑ .()0-9]*?):\*\*/g;
const inline = s => {
  s = esc(s);
  s = s.replace(SP, (m, n) => `<b class="sp">${nameCase(n)}</b>`);
  s = s.replace(/\*\(fixed line\)\*/g, '<span class="fx">fixed line</span>');
  s = s.replace(/\*\(([^)]*)\)\*/g, '<i class="par">($1)</i>');
  s = s.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
  s = s.replace(/(^|[\s("“])\*([^*\s][^*]*?)\*/g, '$1<em>$2</em>');
  s = s.replace(/`([^`]+)`/g, '<code>$1</code>');
  return s;
};
const ROWS = ['AMOS', 'NELL', 'ROSA', 'BEA', 'TOM', 'SILAS', 'NATHAN', 'JUNE', 'ARCHIE', 'BERTHA', 'PIKE', 'DANE', 'HARKER'];
const rowOf = n => { const k = n.replace(/ \(1891\)$/, ''); return ROWS.includes(k) ? k : 'OTHERS'; };

// split into intro, voice guide, chapters
const parts = md.split(/^## /m);
const introRaw = parts[0];
const sections = parts.slice(1).map(p => { const nl = p.indexOf('\n'); return { h: p.slice(0, nl).trim(), body: p.slice(nl + 1) }; });

const title = (introRaw.match(/^# (.*)$/m) || [, 'Proposed dialogue'])[1];
const introLines = introRaw.split('\n').filter(l => l && !l.startsWith('# '));
const introP = introLines.filter(l => !l.startsWith('- ')).map(l => `<p>${inline(l)}</p>`).join('');
const introL = introLines.filter(l => l.startsWith('- ')).map(l => `<li>${inline(l.slice(2))}</li>`).join('');

const table = raw => {
  const rows = raw.trim().split('\n').filter(l => l.startsWith('|'));
  const cells = r => r.trim().replace(/^\||\|$/g, '').split('|').map(c => c.trim());
  const head = cells(rows[0]), body = rows.slice(2).map(cells);
  return `<div class="tw"><table class="stack"><thead><tr>${head.map(h => `<th>${inline(h)}</th>`).join('')}</tr></thead><tbody>${body.map(r => `<tr>${r.map((c, k) => `<td data-l="${esc(head[k] || '')}"><span>${inline(c)}</span></td>`).join('')}</tr>`).join('')}</tbody></table></div>`;
};

const renderBlocks = raw => {
  const lines = raw.split('\n');
  let h = '', i = 0;
  while (i < lines.length) {
    const l = lines[i];
    if (!l.trim()) { i++; continue; }
    if (l.startsWith('>')) {
      const q = [];
      while (i < lines.length && lines[i].startsWith('>')) { q.push(lines[i].replace(/^>\s?/, '')); i++; }
      const first = q[0];
      const lab = first.match(/^\*\*([^*]+?)(:)?\*\*\s*(.*)$/);
      let kind = 'note', label = 'Note', rest = first;
      if (lab) { label = lab[1].replace(/:$/, ''); rest = lab[3]; kind = /^choice/i.test(label) ? 'choice' : /^variant/i.test(label) ? 'variant' : 'note'; }
      const items = q.slice(1).filter(x => x.startsWith('- ')).map(x => `<li>${inline(x.slice(2))}</li>`).join('');
      const more = q.slice(1).filter(x => x && !x.startsWith('- ')).map(x => `<p>${inline(x)}</p>`).join('');
      h += `<div class="box ${kind}"><span class="bl">${inline(label)}</span>${rest ? `<p>${inline(rest)}</p>` : ''}${items ? `<ul>${items}</ul>` : ''}${more}</div>`;
      continue;
    }
    const d = l.match(/^\*\*([A-ZÁÉÍÓÚÑ][A-ZÁÉÍÓÚÑ .()0-9]*?):\*\*\s*(.*)$/);
    if (d) { h += `<p class="ln"><b class="who">${nameCase(d[1])}</b><span>${inline(d[2])}</span></p>`; i++; continue; }
    if (/^\*[^*].*\*$/.test(l.trim())) { h += `<p class="act">${inline(l.trim().slice(1, -1))}</p>`; i++; continue; }
    h += `<p>${inline(l)}</p>`; i++;
  }
  return h;
};

const IDRE = /^(P0\d|C\d_0\d|E0\d)\s+(.*)$/;
const scenes = [];
let voiceHtml = '', chapHtml = '', nav = [['voice', 'Voice guide']];
for (const s of sections) {
  if (/^voice guide/i.test(s.h)) { voiceHtml = table(s.body); continue; }
  const cid = s.h.split(':')[0].toLowerCase().replace(/[^a-z0-9]+/g, '-');
  const chapName = s.h.split(':')[0].trim(), chapTitle = (s.h.split(':')[1] || '').trim();
  nav.push([cid, chapName]);
  const scs = s.body.split(/^### /m);
  let pre = scs[0].trim(), body = '', chips = [];
  for (const sc of scs.slice(1)) {
    const nl = sc.indexOf('\n'); const head = sc.slice(0, nl).trim(); const text = sc.slice(nl + 1);
    const m = head.match(IDRE);
    if (m) {
      const id = m[1], t = m[2];
      const counts = {};
      for (const x of text.matchAll(SP)) { const r = rowOf(x[1]); counts[r] = (counts[r] || 0) + 1; }
      scenes.push({ id, t, ch: chapName, counts });
      chips.push(`<a href="#${id.toLowerCase()}">${id}</a>`);
      body += `<article class="sc" id="${id.toLowerCase()}"><header><span class="sid">${id}</span><h3>${inline(t)}</h3></header>${renderBlocks(text)}</article>`;
    } else {
      body += `<article class="sc aside"><header><h3>${inline(head)}</h3></header>${renderBlocks(text)}</article>`;
    }
  }
  chapHtml += `<section id="${cid}" class="band ch"><div class="wrap"><div class="chh"><h2>${esc(chapName)}<span>${inline(chapTitle)}</span></h2><nav class="chips" aria-label="${esc(chapName)} scenes">${chips.join('')}</nav></div>${pre ? renderBlocks(pre) : ''}<div class="script">${body}</div></div></section>\n`;
}

// matrix data and finding
const rowsAll = [...ROWS, 'OTHERS'];
const tot = r => scenes.reduce((a, s) => a + (s.counts[r] || 0), 0);
const inScenes = r => scenes.filter(s => s.counts[r]).length;
const lastOf = r => { const f = scenes.filter(s => s.counts[r]); return f.length ? f[f.length - 1].id : '—'; };
const max = Math.max(...scenes.flatMap(s => rowsAll.map(r => s.counts[r] || 0)));
const totalLines = rowsAll.reduce((a, r) => a + tot(r), 0);
const amosScenes = inScenes('AMOS'), nellScenes = inScenes('NELL');
const nellOnlyEnd = scenes.slice(-4).every(s => !s.counts.AMOS);
const finding = `Amos speaks in ${amosScenes} of ${scenes.length} scenes and Nell in ${nellScenes}; Bea’s voice stops at ${lastOf('BEA')}${nellOnlyEnd ? ', and the last four scenes are Nell’s' : ''}`;
const chapters = [...new Set(scenes.map(s => s.ch))];
const shortCh = c => c === 'Prologue' ? 'Pro.' : c === 'Epilogue' ? 'Epi.' : c.replace('Chapter ', 'Ch. ').replace('One', '1').replace('Two', '2').replace('Three', '3').replace('Four', '4').replace('Five', '5').replace('Six', '6');
let mx = `<div class="mh"></div>`;
mx += chapters.map(c => `<div class="mc" style="grid-column:span ${scenes.filter(s => s.ch === c).length}">${shortCh(c)}</div>`).join('') + `<div class="mh r">Lines</div>`;
mx += `<div class="mh"></div>` + scenes.map((s, i) => `<a class="mi${i && scenes[i - 1].ch !== s.ch ? ' gap' : ''}" href="#${s.id.toLowerCase()}" title="${esc(s.id + ' ' + s.t)}">${s.id.replace(/^C\d_0/, '').replace(/^P0/, 'P').replace(/^E0/, 'E')}</a>`).join('') + `<div class="mh"></div>`;
for (const r of rowsAll) {
  mx += `<div class="mn">${r === 'OTHERS' ? 'Others' : nameCase(r)}</div>`;
  mx += scenes.map((s, i) => { const n = s.counts[r] || 0; const d = n ? Math.max(5, Math.round(Math.sqrt(n / max) * 20)) : 0; return `<div class="cell${i && scenes[i - 1].ch !== s.ch ? ' gap' : ''}">${n ? `<i class="${r === 'NELL' ? 'nl' : r === 'AMOS' ? 'am' : 'ot'}" style="width:${d}px;height:${d}px" title="${esc(nameCase(r) + ', ' + s.id + ': ' + n + (n === 1 ? ' line' : ' lines'))}"></i>` : ''}</div>`; }).join('');
  mx += `<div class="mt">${tot(r)}</div>`;
}

const mapLink = mapUrl ? ` Places are on the <a href="${esc(mapUrl)}">map design page</a>.` : '';
const page = `<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Names We Keep dialogue draft</title>
<meta name="claude:search" content="A first-draft script of proposed dialogue for an original Western narrative game set in 1903 and 1910: one key scene for each of 36 story missions, with player choices, route variants and a voice guide. Opens with a dot chart of which character speaks in which scene. Set like a printed playbook in ink, newsprint and card red. Also called a screenplay draft, game script or dialogue pass.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=League+Gothic&family=Newsreader:ital,opsz,wght@0,6..72,400;0,6..72,600;1,6..72,400&display=swap" rel="stylesheet">
<style>
/* VOICE work: a script draft for writers and voice directors; calm, long-form, easy to scan
   IDEA a printed playbook from Mercy's press: hanging speaker names, set type, a second run in card red
   PICTURE a dot chart of every speaking part across all 36 scenes, Nell in card red, Amos in ink
   COLOUR newsprint white, ink, card red; ink masthead band shared with the visual requirements page
   TYPE League Gothic for names and headings + Newsreader for lines and directions
   LAYOUT masthead: title and finding across the top, chart full width beneath; script in one reading column; phone: names above lines */
:root{color-scheme:light dark;--bg:light-dark(#fbfaf7,#14120f);--ink:light-dark(#1a1714,#ece7dd);--mute:light-dark(#5b544b,#aaa296);--hair:light-dark(#dcd6cb,#38332c);--panel:light-dark(#f2efe9,#1c1915);--red:light-dark(#b3192b,#f2695e);--blue:light-dark(#2d5573,#93b8d4);--band:#171410;--bink:#efe9de;--bmute:#b5ad9f;--disp:"League Gothic","Arial Narrow",sans-serif;--text:"Newsreader",Georgia,serif}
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
.mast h1{font:400 clamp(60px,9vw,116px)/1 var(--disp);margin:0;text-wrap:balance}
.top{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.1fr);gap:16px 48px;align-items:end}
.top .sub{color:var(--bmute);font-size:15px;margin:10px 0 0}
.how{font-size:15.5px;color:var(--bmute)}
.how p{margin:0 0 6px}
.how ul{margin:0;padding-left:1.1em}
.how li{margin-bottom:4px}
.how strong,.how em{color:var(--bink)}
.fig{margin:clamp(24px,3vw,40px) 0 0}
.fig h2{font:400 clamp(26px,2.6vw,34px)/1.1 var(--disp);margin:0 0 14px;text-wrap:balance}
.mxw{overflow-x:auto}
.mx{display:grid;grid-template-columns:6.5em repeat(${scenes.length},minmax(18px,1fr)) 3.2em;min-width:820px;align-items:center}
.mc{font:400 17px/1 var(--disp);color:var(--bink);border-bottom:1px solid #4a433a;padding:0 0 5px 3px}
.mh{font-size:13px;color:var(--bmute)}
.mh.r,.mt{text-align:right;font-variant-numeric:tabular-nums}
.mi{font-size:12.5px;color:var(--bmute);text-align:center;text-decoration:none;padding:5px 0 3px;display:block}
.mi:hover{color:var(--bink)}
.mn{font-size:14px;color:var(--bink);padding:3px 0;white-space:nowrap}
.cell{height:27px;display:grid;place-items:center;border-bottom:1px solid #2c2722}
.gap{margin-left:6px}
.cell i{display:block;border-radius:50%}
.cell .am{background:var(--bink)}
.cell .nl{background:#f2695e}
.cell .ot{background:#8f877c}
.mt{font-size:14px;color:var(--bink);border-bottom:1px solid #2c2722;height:27px;line-height:27px}
.cap{font-size:14px;color:var(--bmute);margin:12px 0 0}
.nav{background:var(--bg);border-bottom:1px solid var(--hair);padding-block:0;z-index:5}
@media(min-width:900px){.nav{position:sticky;top:0}}
.scroll{display:flex;gap:2px;overflow-x:auto;white-space:nowrap}
.scroll a{flex:none;display:inline-flex;align-items:center;min-height:46px;padding:0 10px;text-decoration:none;font:400 20px/1 var(--disp)}
.ch:nth-of-type(odd){background:var(--panel)}
.chh{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:10px 40px;align-items:end;border-top:5px solid var(--ink);position:relative;padding-top:14px;margin-bottom:10px}
.chh::before{content:"";position:absolute;left:0;right:0;top:3px;border-top:1px solid var(--ink)}
.chh h2{font:400 clamp(40px,4.6vw,54px)/1.02 var(--disp);margin:0}
.chh h2 span{display:block;font-size:.62em;color:var(--mute)}
.chips{display:flex;flex-wrap:wrap;gap:6px;justify-content:flex-end}
.chips a{font-size:14px;border:1px solid var(--hair);padding:6px 10px;text-decoration:none;min-height:36px;display:inline-flex;align-items:center}
.script{max-width:860px}
.sc{padding-top:30px}
.sc header{display:flex;align-items:baseline;gap:14px;border-bottom:1px solid var(--hair);padding-bottom:6px;margin-bottom:12px}
.sid{font-size:14px;font-weight:600;color:var(--mute);flex:none}
.sc h3{font:400 32px/1.05 var(--disp);margin:0}
.sc.aside h3{font-size:24px;color:var(--mute)}
.ln{display:grid;grid-template-columns:8em minmax(0,1fr);gap:0 18px;margin:0 0 9px}
.who{font:400 20px/1.35 var(--disp);text-align:right;padding-top:1px}
.act{font-style:italic;margin:14px 0 12px;padding-left:calc(8em + 18px);color:var(--ink)}
.sc>p:not(.ln):not(.act){padding-left:calc(8em + 18px)}
.par{color:var(--mute)}
.sp{font:400 1.12em/1 var(--disp);margin-right:3px}
.fx{font-size:12.5px;font-weight:600;color:var(--red);border:1px solid currentColor;border-radius:2px;padding:0 5px;margin-left:6px;white-space:nowrap;vertical-align:2px}
.box{margin:14px 0 16px calc(8em + 18px);background:var(--bg);border:1px solid var(--hair);padding:12px 16px;font-size:16px}
.ch:nth-of-type(even) .box{background:var(--panel)}
.box p{margin:4px 0}
.box ul{margin:6px 0 0;padding-left:1.1em}
.box li{margin-bottom:6px}
.bl{display:block;font:400 20px/1.1 var(--disp)}
.choice .bl{color:var(--red)}
.note .bl{color:var(--blue)}
.variant .bl{color:var(--mute)}
.tw{overflow-x:auto}
table{width:100%;border-collapse:collapse;font-size:15.5px}
th{text-align:left;font-weight:600;font-size:14px;color:var(--mute);border-bottom:2px solid var(--ink);padding:8px 10px}
td{border-bottom:1px solid var(--hair);padding:9px 10px;vertical-align:top}
td:first-child{font:400 20px/1.3 var(--disp)}
.vh{font:400 clamp(40px,4.6vw,54px)/1.02 var(--disp);margin:0 0 16px;border-top:5px solid var(--ink);padding-top:14px;position:relative}
.vh::before{content:"";position:absolute;left:0;right:0;top:3px;border-top:1px solid var(--ink)}
.foot{background:var(--band);color:var(--bmute);font-size:15px}
.foot a{color:var(--bink)}
@media(max-width:900px){.top{grid-template-columns:minmax(0,1fr)}.chh{grid-template-columns:minmax(0,1fr)}.chips{justify-content:flex-start}}
@media(max-width:600px){.ln{grid-template-columns:minmax(0,1fr)}.who{text-align:left;font-size:19px}.act,.sc>p:not(.ln):not(.act){padding-left:0}.box{margin-left:0}table{font-size:14px}.stack thead{display:none}.stack tr{display:grid;padding-block:10px;border-bottom:1px solid var(--hair)}.stack td{display:grid;grid-template-columns:6.5em minmax(0,1fr);gap:10px;border:0;padding:3px 0}.stack td::before{content:attr(data-l);font:600 13px var(--text);color:var(--mute)}}
</style>
</head>
<body>
<header class="mast band"><div class="wrap">
 <div class="top">
  <div><h1>Proposed dialogue</h1><p class="sub">The Names We Keep, draft 1. One key scene for each of the 36 missions; ${totalLines} spoken lines. Visual staging is on the <a href="https://claude.ai/artifact/GCYMcfLgNPygDz6VxQVscT">visual requirements page</a>.${mapLink} An unofficial fan concept.</p></div>
  <div class="how">${introP}<ul>${introL}</ul></div>
 </div>
 <figure class="fig">
  <h2>${finding}</h2>
  <div class="mxw"><div class="mx" role="img" aria-label="Dot chart of spoken lines per character in each of the ${scenes.length} scenes">${mx}</div></div>
  <figcaption class="cap">Dot area is the number of lines a character speaks in that scene; Nell in red, Amos in white, everyone else in grey. Select a scene number to jump to it.</figcaption>
 </figure>
</div></header>
<nav class="nav band" aria-label="Chapters"><div class="wrap scroll">${nav.map(n => `<a href="#${n[0]}">${esc(n[1])}</a>`).join('')}</div></nav>
<main>
<section id="voice" class="band"><div class="wrap"><h2 class="vh">Twelve voices, each with one thing they never do</h2>${voiceHtml}</div></section>
${chapHtml}</main>
<footer class="foot band"><div class="wrap">Proposed dialogue, draft 1. Source file: docs/DIALOGUE_DRAFT.md, written from docs/STORY_BIBLE.md. Original dialogue for an unofficial fan concept; not affiliated with or endorsed by Rockstar Games.</div></footer>
</body>
</html>
`;
fs.writeFileSync(out, page);
console.log(JSON.stringify({ scenes: scenes.length, totalLines, finding, perRow: Object.fromEntries(rowsAll.map(r => [r, [tot(r), inScenes(r), lastOf(r)]])) }));
