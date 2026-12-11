'use strict';
// Story dates are 'YYYY-MM-DD' strings in UTC. ISO strings sort correctly as text.

const DAY = 86400000;
const parse = s => { const [y, m, d] = s.split('-').map(Number); return Date.UTC(y, m - 1, d); };
const fmt = t => new Date(t).toISOString().slice(0, 10);
const addDays = (s, n) => fmt(parse(s) + n * DAY);
const isDate = s => typeof s === 'string' && /^\d{4}-\d{2}-\d{2}$/.test(s) && fmt(parse(s)) === s;
const later = (a, b) => (a > b ? a : b);
const earlier = (a, b) => (a < b ? a : b);
const month = s => Number(s.slice(5, 7));
const NEVER = '9999-12-31';

module.exports = { parse, fmt, addDays, isDate, later, earlier, month, NEVER };
