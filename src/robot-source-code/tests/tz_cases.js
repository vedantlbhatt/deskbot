// Run with TZ=<zone>. Uses the phone page's own tzList() (cut out of src/page.h) as a phone in that zone would,
// "sets up" the robot at a given moment, then writes the truth (local minutes of the day, calendar days to each
// target date) every 15 minutes for two years, for tz_test.cpp to compare against the robot's own code.
const fs = require('fs');
const page = fs.readFileSync(process.argv[2], 'utf8');
const src = page.match(/function tzList\(\)\{.*?return out\.join\(';'\);\}/)[0];
const realNow = Date.now;
const setAt = Number(process.argv[3]);                    // moment the page was opened, unix seconds
Date.now = () => setAt * 1000;
const tzList = eval('(' + src + ')');
const tz = -new Date(setAt * 1000).getTimezoneOffset(), tzs = tzList();
Date.now = realNow;
const day0 = new Date(setAt * 1000);
const targets = [1, 2, 3, 7, 30, 60, 90, 120, 200, 300, 400, 500, 700].map(k => {
  const d = new Date(day0.getFullYear(), day0.getMonth(), day0.getDate() + k);          // what the date box gives
  return Math.round(d.getTime() / 1000);                                                 // exactly what page.h sends as "at"
});
const ymd = t => { const d = new Date(t * 1000); return Date.UTC(d.getFullYear(), d.getMonth(), d.getDate()) / 86400000; };
const days = targets.map(at => ymd(at));                                                   // exactly what page.h sends as "day"
const out = [`${tz} ${tzs || '-'}`, targets.join(' '), days.join(' ')];
for (let n = setAt; n < setAt + 2 * 366 * 86400; n += 900) {
  const d = new Date(n * 1000), lm = d.getHours() * 60 + d.getMinutes();
  const exp = targets.map(at => at > n ? ymd(at) - ymd(n) : (ymd(n) === ymd(at) ? 0 : -2));   // -2: the day has ended
  out.push(n + ' ' + lm + ' ' + exp.join(' '));
}
fs.writeFileSync(process.argv[4], out.join('\n') + '\n');
console.log(`${process.env.TZ}: tz ${tz}, clock changes "${tzs}", ${out.length - 3} moments`);
