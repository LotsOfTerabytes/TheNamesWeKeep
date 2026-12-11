'use strict';
// Turns a condition into a short sentence for designers and artists.
function condText(k) {
  if (!k || k === true) return 'always';
  if (k.all) return k.all.map(condText).join(' and ');
  if (k.any) return `(${k.any.map(condText).join(' or ')})`;
  if (k.not) return `not ${condText(k.not)}`;
  if ('knows' in k) return `${k.knows} knows ${k.fact}`;
  if ('fact' in k) return 'eq' in k ? `${k.fact} is ${JSON.stringify(k.eq)}` : k.fact;
  if ('flag' in k) return 'eq' in k ? `${k.flag} = ${k.eq}` : k.in ? `${k.flag} in ${k.in.join('/')}` : `${k.flag} set`;
  if ('mission' in k) return k.is ? `${k.mission} ${k.is}` : k.in ? `${k.mission} ${k.in.join(' or ')}` : `${k.mission} complete`;
  if ('band' in k) return `${k.band}${k.person ? ` (${k.person})` : ''} ${k.is ? `is ${k.is}` : `at least ${k.atLeast}`}`;
  if ('value' in k) return [('lt' in k) && `${k.value} < ${k.lt}`, ('gte' in k) && `${k.value} ≥ ${k.gte}`].filter(Boolean).join(' and ');
  if ('protagonist' in k) return `playing ${k.protagonist}`;
  if ('date' in k) return [k.date.from && `from ${k.date.from}`, k.date.before && `before ${k.date.before}`].filter(Boolean).join(' ');
  return JSON.stringify(k);
}
module.exports = { condText };
