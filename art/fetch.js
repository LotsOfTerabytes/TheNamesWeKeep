// Downloads the public-domain (CC0) scans that art/SOURCES.md lists, to Saved/Art/raw/polyhaven (not in Git).
// node art/fetch.js            downloads what is missing and checks every file against the site's own MD5.
const fs = require('fs'), path = require('path'), crypto = require('crypto');
const root = path.join(__dirname, '..');
const out = path.join(root, 'Saved', 'Art', 'raw', 'polyhaven');
const headers = { 'User-Agent': 'generic-asset-fetch/1.0' };
const list = [...fs.readFileSync(path.join(__dirname, 'SOURCES.md'), 'utf8').matchAll(/^\| `(\w+)` \| (\w+) \| ([\w, ]+) \|/gm)]
  .map(([, id, res, maps]) => ({ id, res, maps: maps.split(',').map(s => s.trim()) }));
async function one({ id, res, maps }) {
  const files = await (await fetch(`https://api.polyhaven.com/files/${id}`, { headers })).json();
  for (const map of maps) {
    const pick = files[map] && files[map][res] && (files[map][res].jpg || files[map][res].png);
    if (!pick) throw new Error(`${id}: no ${map} at ${res}; it has ${Object.keys(files).join(' ')}`);
    if (!/^https:\/\/dl\.polyhaven\.org\//.test(pick.url)) throw new Error(`${id}: unexpected address ${pick.url}`);
    const file = path.join(out, `${id}_${map}${path.extname(pick.url)}`);
    const good = () => fs.existsSync(file) && crypto.createHash('md5').update(fs.readFileSync(file)).digest('hex') === pick.md5;
    if (good()) continue;
    fs.writeFileSync(file, Buffer.from(await (await fetch(pick.url, { headers })).arrayBuffer()));
    if (!good()) { fs.unlinkSync(file); throw new Error(`${id} ${map}: the download is damaged`); }
    console.log(path.basename(file), (pick.size / 1e6).toFixed(1) + ' MB');
  }
}
(async () => {
  fs.mkdirSync(out, { recursive: true });
  const results = await Promise.allSettled(list.map(one));
  const bad = results.filter(r => r.status === 'rejected');
  bad.forEach(r => console.error(r.reason.message));
  const total = fs.readdirSync(out).reduce((sum, f) => sum + fs.statSync(path.join(out, f)).size, 0);
  console.log(`${list.length - bad.length} of ${list.length} sources ready, ${(total / 1e6).toFixed(0)} MB`);
  process.exit(bad.length ? 1 : 0);
})();
