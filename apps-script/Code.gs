// =====================================================================
// THINKING OUT LOUD — Google Apps Script for the voice pendant (v1.1.0)
// The pendant records, this script listens: speech to text → a language model sorts → code checks →
// .md notes in a Drive folder (your Obsidian vault) → Telegram. Evening and Sunday summaries.
//
// No keys in code. Project Settings → Script properties:
//   SECRET_KEY                           must match SHARED_SECRET in the pendant's secrets.h (letters and digits)
//   OPENAI_API_KEY                       speech to text
//   STT_MODEL (optional)                 default gpt-4o-mini-transcribe ($0.003/min); whisper-1 is $0.006/min
//   LLM (optional)                       which model sorts: nemotron (default), openai, claude or gemini
//     nemotron → NEBIUS_API_KEY, NEBIUS_MODEL   Nebius Token Factory, the same as Room Intelligence
//     openai   → OPENAI_API_KEY (the same key as speech to text), model gpt-5-nano
//     claude   → ANTHROPIC_API_KEY, model claude-haiku-5-5
//     gemini   → GEMINI_API_KEY (Google AI Studio, paid tier for private notes), model gemini-3.1-flash-lite
//   LLM_MODEL (optional)                 another model of the same service, e.g. gpt-5-mini
//   TELEGRAM_BOT_TOKEN, TELEGRAM_CHAT_ID Telegram bot, the same as Room Intelligence
//   NOTES_FOLDER_ID                      the Drive folder inside your Obsidian vault (the id from its URL)
//   LANG (optional)                      en or ru: language of the summaries
//   KEEP_AUDIO (optional)                true = keep the audio in a Drive folder "Pendant audio"; default: deleted
//
// After pasting: checkSetup(), setupTriggers(), then Deploy → New deployment → Web app,
// Execute as: Me, Who has access: Anyone. Copy the /exec URL into the pendant's secrets.h (APPS_URL).
// =====================================================================

const CODE_VERSION   = '1.1.0';
const TYPES          = ['thought', 'task', 'idea', 'question'];
const EMOJI          = { thought: '💭', task: '✅', idea: '💡', question: '❓' };
const WORDS = {
  en: { thought: 'thought', task: 'task', idea: 'idea', question: 'question', day: 'Day summary', week: 'Week summary',
        none: 'No notes today.', keep: 'Worth keeping', related: 'Related', inbox: 'Inbox: the sorting did not pass the checks, so this is your note as you said it.' },
  ru: { thought: 'мысль', task: 'задача', idea: 'идея', question: 'вопрос', day: 'Итог дня', week: 'Итог недели',
        none: 'Сегодня заметок нет.', keep: 'Стоит запомнить', related: 'Связано', inbox: 'Входящие: раскладка не прошла проверки, поэтому заметка — как ты её сказала.' },
};
const LOG_SHEET = 'Notes';
// The sorting model. All four speak the same OpenAI-style chat API, so only the address, key and model change.
// extra: settings that keep the model from long reasoning; if a service rejects them, the call is repeated without them.
const LLM_PRESETS = {
  nemotron: { base: 'https://api.tokenfactory.nebius.com/v1', keyProp: 'NEBIUS_API_KEY', modelProp: 'NEBIUS_MODEL', model: '',
              extra: { chat_template_kwargs: { enable_thinking: false } } },
  openai:   { base: 'https://api.openai.com/v1', keyProp: 'OPENAI_API_KEY', model: 'gpt-5-nano', reasoning: true,
              extra: { reasoning_effort: 'minimal' } },
  claude:   { base: 'https://api.anthropic.com/v1', keyProp: 'ANTHROPIC_API_KEY', model: 'claude-haiku-5-5', extra: {} },
  gemini:   { base: 'https://generativelanguage.googleapis.com/v1beta/openai', keyProp: 'GEMINI_API_KEY', model: 'gemini-3.1-flash-lite', extra: {} },
};


// ========== HELPERS ==========

function prop_(name, required) {
  const v = PropertiesService.getScriptProperties().getProperty(name);
  if (required && !v) throw new Error('Script property ' + name + ' is not set');
  return v;
}
function lang_(e) { const l = (e && e.parameter && e.parameter.lang) || prop_('LANG', false) || 'en'; return l === 'ru' ? 'ru' : 'en'; }
function json_(obj) { return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON); }
function tz_() { return Session.getScriptTimeZone(); }
function fmt_(d, f) { return Utilities.formatDate(d, tz_(), f); }
function words_(s) { return String(s).toLowerCase().replace(/[^\p{L}\p{N}\s-]/gu, ' ').split(/\s+/).filter(w => w.length >= 4); }
function safeName_(s) { return String(s).replace(/[\\/:*?"<>|#^\[\]]/g, ' ').replace(/\s+/g, ' ').trim().slice(0, 80); }

function logSheet_() {
  const props = PropertiesService.getScriptProperties();
  let id = props.getProperty('LOG_SHEET_ID'), ss = null;
  if (id) { try { ss = SpreadsheetApp.openById(id); } catch (err) { ss = null; } }
  if (!ss) {
    ss = SpreadsheetApp.create('Pendant log');
    props.setProperty('LOG_SHEET_ID', ss.getId());
  }
  let sh = ss.getSheetByName(LOG_SHEET);
  if (!sh) {
    sh = ss.insertSheet(LOG_SHEET);
    sh.appendRow(['When', 'Day', 'Type', 'Title', 'Tags', 'File', 'Seconds', 'Battery %', 'Inbox']);
    sh.setFrozenRows(1);
  }
  return sh;
}
function rowsFor_(fromDay, toDay) {           // log rows with Day between fromDay and toDay (yyyy-MM-dd)
  const v = logSheet_().getDataRange().getValues().slice(1);
  return v.filter(r => { const d = r[1] instanceof Date ? fmt_(r[1], 'yyyy-MM-dd') : String(r[1]); return d >= fromDay && d <= toDay; })
          .map(r => ({ when: r[0], day: r[1] instanceof Date ? fmt_(r[1], 'yyyy-MM-dd') : String(r[1]), type: r[2], title: r[3], tags: String(r[4] || ''), file: r[5], inbox: r[8] === true }));
}


// ========== FROM THE PENDANT ==========

function doPost(e) {
  if (!e || !e.postData) return json_({ ok: false, error: 'doPost is called by the pendant, not manually' });
  const p = e.parameter || {};
  if (p.secret !== prop_('SECRET_KEY', true)) return json_({ ok: false, error: 'forbidden' });
  if (p.action !== 'audio') return json_({ ok: false, error: 'unknown action' });
  try {
    const bytes = Utilities.base64Decode(e.postData.contents);
    const blob = Utilities.newBlob(bytes, 'audio/wav', p.name || 'thought.wav');
    if (prop_('KEEP_AUDIO', false) === 'true') audioFolder_().createFile(blob);
    const text = transcribe_(blob);                       // throws on failure → the pendant keeps the file and tries later
    if (!text) return json_({ ok: true, notes: 0, empty: true });
    const notes = saveThought_(text, { seconds: Number(p.sec) || 0, battery: Number(p.bat) || '', lang: lang_(e), name: p.name || '' });
    return json_({ ok: true, notes: notes.length });
  } catch (err) {
    Logger.log('doPost: ' + err);
    return json_({ ok: false, error: String(err).slice(0, 200) });
  }
}

function doGet(e) {
  const p = (e && e.parameter) || {};
  if (p.action === 'summary') {
    if (p.secret !== prop_('SECRET_KEY', true)) return json_({ ok: false, error: 'forbidden' });
    const today = fmt_(new Date(), 'yyyy-MM-dd');
    const saved = JSON.parse(prop_('DAY_SUMMARY', false) || '{}');
    if (saved.date === today) return json_(Object.assign({ ok: true }, saved));
    return json_(Object.assign({ ok: true }, dayCounts_(today, lang_(e))));
  }
  return ContentService.createTextOutput('Thinking out loud v' + CODE_VERSION + ' is running');
}

function audioFolder_() {
  const it = DriveApp.getFoldersByName('Pendant audio');
  return it.hasNext() ? it.next() : DriveApp.createFolder('Pendant audio');
}


// ========== SPEECH TO TEXT ==========

function transcribe_(blob) {
  const res = UrlFetchApp.fetch('https://api.openai.com/v1/audio/transcriptions', {
    method: 'post',
    headers: { Authorization: 'Bearer ' + prop_('OPENAI_API_KEY', true) },
    payload: { file: blob, model: prop_('STT_MODEL', false) || 'gpt-4o-mini-transcribe', response_format: 'json' },
    muteHttpExceptions: true
  });
  if (res.getResponseCode() !== 200) throw new Error('Speech to text ' + res.getResponseCode() + ': ' + res.getContentText().slice(0, 300));
  return String(JSON.parse(res.getContentText()).text || '').trim();
}


// ========== A LANGUAGE MODEL SORTS, CODE CHECKS ==========

function llm_() {
  const name = String(prop_('LLM', false) || 'nemotron').trim().toLowerCase();
  const p = LLM_PRESETS[name];
  if (!p) throw new Error('Script property LLM must be nemotron, openai, claude or gemini, not "' + name + '"');
  const model = prop_('LLM_MODEL', false) || (p.modelProp ? prop_(p.modelProp, true) : p.model);
  return Object.assign({ name: name, key: prop_(p.keyProp, true), modelId: model }, p);
}

function llmChat_(system, user, maxTokens) {
  const L = llm_();
  const body = { model: L.modelId, messages: [{ role: 'system', content: system }, { role: 'user', content: user }] };
  if (L.reasoning) body.max_completion_tokens = (maxTokens || 700) + 1000;   // room for its short reasoning
  else { body.max_tokens = maxTokens || 700; body.temperature = 0.2; }
  const call = (b) => UrlFetchApp.fetch(L.base + '/chat/completions', {
    method: 'post', contentType: 'application/json',
    headers: { Authorization: 'Bearer ' + L.key },
    payload: JSON.stringify(b), muteHttpExceptions: true
  });
  let res = call(Object.assign({}, body, L.extra));
  if (res.getResponseCode() === 400 && Object.keys(L.extra).length) res = call(body);   // the service didn't like an extra setting
  if (res.getResponseCode() !== 200) { Logger.log(L.name + ' ' + res.getResponseCode() + ': ' + res.getContentText().slice(0, 300)); return null; }
  const msg = (JSON.parse(res.getContentText()).choices || [{}])[0].message;
  return msg ? String(msg.content || '') : null;
}

const SORT_PROMPT =
  'You sort a spoken note into separate notes. Reply with JSON only, no other text:\n' +
  '{"notes":[{"type":"thought|task|idea|question","title":"...","text":"...","tags":["..."]}]}\n' +
  'Rules:\n' +
  '- Split only where the speaker clearly changes subject. Usually there is one note.\n' +
  '- "text" is the speaker\'s own words, lightly cleaned of filler words. Add nothing that was not said.\n' +
  '- "title": at most 8 words, in the same language as the speaker.\n' +
  '- "tags": 1 to 3 short lowercase words; reuse a tag from the list below when it fits.\n' +
  '- type: task = something to do; idea = something to make or try; question = something to find out; thought = anything else.';

// Returns notes that passed every check, or one "inbox" note with the words as spoken
function sortThought_(text, knownTags) {
  const raw = llmChat_(SORT_PROMPT, 'Known tags: ' + (knownTags.join(', ') || 'none') + '\n\nTranscript:\n' + text);
  const checked = checkNotes_(raw, text);
  if (checked.ok) return checked.notes;
  Logger.log('Checks failed (' + checked.why + '), saving as inbox');
  const first = text.split(/\s+/).slice(0, 8).join(' ');
  return [{ type: 'thought', title: first, text: text, tags: ['inbox'], inbox: true }];
}

function checkNotes_(raw, transcript) {
  if (!raw) return { ok: false, why: 'no answer' };
  let data;
  try { data = JSON.parse(raw.replace(/^```(json)?/i, '').replace(/```\s*$/, '').trim()); } catch (err) { return { ok: false, why: 'not JSON' }; }
  const notes = data && data.notes;
  if (!Array.isArray(notes) || notes.length < 1 || notes.length > 5) return { ok: false, why: 'note count' };
  const said = new Set(words_(transcript)); let covered = new Set();
  for (const n of notes) {
    if (TYPES.indexOf(n.type) < 0) return { ok: false, why: 'type ' + n.type };
    if (!n.title || String(n.title).length > 80) return { ok: false, why: 'title' };
    if (!n.text || !String(n.text).trim()) return { ok: false, why: 'empty text' };
    const w = words_(n.text), fresh = w.filter(x => !said.has(x));
    if (w.length && fresh.length / w.length > 0.2) return { ok: false, why: 'new words: ' + fresh.slice(0, 5).join(' ') };
    w.forEach(x => covered.add(x));
    n.tags = (Array.isArray(n.tags) ? n.tags : []).map(t => String(t).toLowerCase().trim()).filter(t => /^[\p{L}\p{N}-]{1,24}$/u.test(t)).slice(0, 3);
    if (!n.tags.length) n.tags = [n.type];
  }
  if (said.size >= 8 && covered.size / said.size < 0.6) return { ok: false, why: 'too much left out' };
  return { ok: true, notes: notes };
}


// ========== NOTES ==========

function saveThought_(text, meta) {
  const L = WORDS[meta.lang], now = new Date(), day = fmt_(now, 'yyyy-MM-dd');
  const recent = rowsFor_(fmt_(new Date(now.getTime() - 30 * 864e5), 'yyyy-MM-dd'), day);
  const known = Array.from(new Set(recent.flatMap(r => r.tags.split(',').map(t => t.trim()).filter(Boolean)))).slice(0, 60);
  const notes = sortThought_(text, known);
  const folder = DriveApp.getFolderById(prop_('NOTES_FOLDER_ID', true));
  const sh = logSheet_();
  notes.forEach((n, i) => {
    const stamp = fmt_(new Date(now.getTime() + i * 60000), 'yyyy-MM-dd HHmm');
    const name = safeName_(stamp + ' — ' + n.title);
    const related = recent.filter(r => !r.inbox && n.tags.some(t => r.tags.split(',').map(x => x.trim()).indexOf(t) >= 0)).slice(-3).map(r => '[[' + r.file + ']]');
    const md = ['---', 'type: ' + n.type, 'date: ' + fmt_(now, 'yyyy-MM-dd HH:mm'), 'tags: [' + n.tags.join(', ') + ']', 'source: pendant',
      'seconds: ' + meta.seconds, '---', '', '# ' + n.title, '', n.text.trim(), '',
      (n.inbox ? '> ' + L.inbox + '\n' : '') + (related.length ? L.related + ': ' + related.join(' · ') : '')].join('\n').trim() + '\n';
    folder.createFile(name + '.md', md, MimeType.PLAIN_TEXT);
    sh.appendRow([now, day, n.type, n.title, n.tags.join(', '), name, meta.seconds, meta.battery, !!n.inbox]);
    sendTelegram_(EMOJI[n.type] + ' ' + L[n.type] + ' · ' + n.title + '\n' + n.text.slice(0, 600));
  });
  return notes;
}


// ========== SUMMARIES ==========

function dayCounts_(day, lang) {
  const rows = rowsFor_(day, day), c = { thought: 0, task: 0, idea: 0, question: 0 };
  rows.forEach(r => { if (c[r.type] !== undefined) c[r.type]++; });
  const firstIdea = rows.find(r => r.type === 'idea') || rows.find(r => r.type === 'task') || rows[0];
  return { date: day, thoughts: c.thought, tasks: c.task, ideas: c.idea, questions: c.question,
           line: firstIdea ? (WORDS[lang][firstIdea.type] + ': ' + firstIdea.title) : '' };
}

// Trigger: every evening at 21:00. Code counts; the model only picks which idea to keep, from today's titles.
function daySummary() {
  const lang = prop_('LANG', false) === 'ru' ? 'ru' : 'en', L = WORDS[lang], day = fmt_(new Date(), 'yyyy-MM-dd');
  const rows = rowsFor_(day, day), base = dayCounts_(day, lang);
  if (!rows.length) { sendTelegram_('🌙 ' + L.day + ' · ' + day + '\n' + L.none); PropertiesService.getScriptProperties().setProperty('DAY_SUMMARY', JSON.stringify(base)); return; }
  const candidates = rows.filter(r => r.type === 'idea' || r.type === 'task').map(r => r.title);
  if (candidates.length > 1) {
    const pick = llmChat_('Pick the one note most worth keeping. Reply with its title exactly as written, nothing else.', candidates.join('\n'), 60);
    const hit = pick && candidates.find(t => t.trim().toLowerCase() === pick.trim().replace(/^["“]|["”]$/g, '').toLowerCase());
    if (hit) { const r = rows.find(x => x.title === hit); base.line = L[r.type] + ': ' + hit; }    // anything else: keep the code's choice
  }
  PropertiesService.getScriptProperties().setProperty('DAY_SUMMARY', JSON.stringify(base));
  const lines = TYPES.map(t => { const list = rows.filter(r => r.type === t); return list.length ? EMOJI[t] + ' ' + L[t] + ' (' + list.length + ')\n' + list.map(r => '  · ' + r.title).join('\n') : ''; }).filter(Boolean);
  const msg = '🌙 ' + L.day + ' · ' + day + '\n\n' + lines.join('\n\n') + (base.line ? '\n\n⭐ ' + L.keep + ': ' + base.line : '');
  sendTelegram_(msg);
  const md = ['---', 'type: day', 'date: ' + day, 'source: pendant', '---', '', '# ' + L.day + ' ' + day, '',
    TYPES.map(t => { const list = rows.filter(r => r.type === t); return list.length ? '## ' + L[t] + ' (' + list.length + ')\n' + list.map(r => '- [[' + r.file + ']]').join('\n') : ''; }).filter(Boolean).join('\n\n'),
    '', base.line ? '**' + L.keep + ':** ' + base.line : ''].join('\n');
  DriveApp.getFolderById(prop_('NOTES_FOLDER_ID', true)).createFile(safeName_(day + ' — ' + L.day) + '.md', md, MimeType.PLAIN_TEXT);
}

// Trigger: Sundays at 19:00. Counts and tags by code; no model text, nothing to check.
function weekSummary() {
  const lang = prop_('LANG', false) === 'ru' ? 'ru' : 'en', L = WORDS[lang], now = new Date();
  const from = fmt_(new Date(now.getTime() - 6 * 864e5), 'yyyy-MM-dd'), to = fmt_(now, 'yyyy-MM-dd');
  const rows = rowsFor_(from, to);
  const tagCount = {}; rows.forEach(r => r.tags.split(',').map(t => t.trim()).filter(t => t && t !== 'inbox').forEach(t => tagCount[t] = (tagCount[t] || 0) + 1));
  const top = Object.keys(tagCount).sort((a, b) => tagCount[b] - tagCount[a]).slice(0, 5).map(t => '#' + t + ' ' + tagCount[t]);
  const counts = TYPES.map(t => EMOJI[t] + ' ' + rows.filter(r => r.type === t).length).join('   ');
  const ideas = rows.filter(r => r.type === 'idea').map(r => '  · ' + r.title);
  sendTelegram_('📅 ' + L.week + ' · ' + from + ' — ' + to + '\n' + counts + (top.length ? '\n' + top.join('  ') : '') + (ideas.length ? '\n\n💡\n' + ideas.join('\n') : ''));
}


// ========== TELEGRAM ==========

function sendTelegram_(text) {
  if (!text || !String(text).trim()) return false;
  const res = UrlFetchApp.fetch('https://api.telegram.org/bot' + prop_('TELEGRAM_BOT_TOKEN', true) + '/sendMessage', {
    method: 'post', payload: { chat_id: prop_('TELEGRAM_CHAT_ID', true), text: String(text).slice(0, 4000) }, muteHttpExceptions: true
  });
  if (res.getResponseCode() !== 200) { Logger.log('Telegram ' + res.getResponseCode() + ': ' + res.getContentText()); return false; }
  return true;
}


// ========== SETUP AND TESTS ==========

function setupTriggers() {
  ScriptApp.getProjectTriggers().forEach(t => { if (['daySummary', 'weekSummary'].indexOf(t.getHandlerFunction()) >= 0) ScriptApp.deleteTrigger(t); });
  ScriptApp.newTrigger('daySummary').timeBased().everyDays(1).atHour(21).create();
  ScriptApp.newTrigger('weekSummary').timeBased().onWeekDay(ScriptApp.WeekDay.SUNDAY).atHour(19).create();
  Logger.log('Done: day summary at about 21:00, week summary on Sundays at about 19:00');
}

function checkSetup() {
  const name = String(prop_('LLM', false) || 'nemotron').trim().toLowerCase(), p = LLM_PRESETS[name];
  Logger.log((p ? '✓ sorting model: ' : '✗ unknown LLM: ') + name);
  const llmKeys = p ? [p.keyProp].concat(p.modelProp && !prop_('LLM_MODEL', false) ? [p.modelProp] : []) : [];
  ['SECRET_KEY', 'OPENAI_API_KEY'].concat(llmKeys.filter(k => k !== 'OPENAI_API_KEY'), ['TELEGRAM_BOT_TOKEN', 'TELEGRAM_CHAT_ID', 'NOTES_FOLDER_ID'])
    .forEach(k => Logger.log((prop_(k, false) ? '✓ ' : '✗ missing ') + k));
  try { Logger.log('✓ notes folder: ' + DriveApp.getFolderById(prop_('NOTES_FOLDER_ID', true)).getName()); } catch (err) { Logger.log('✗ notes folder: ' + err); }
  Logger.log('✓ log: ' + logSheet_().getParent().getUrl());
  Logger.log('Time zone: ' + tz_() + ' (Project Settings → Time zone should be Europe/London)');
}

// Runs the whole chain on typed text, without audio: sorting, checks, the .md file, Telegram
function testSort() {
  const notes = saveThought_('Idea for a new screen theme: start with a moodboard, two skies and one metal. ' +
    'And I need to order felt for the pendant tomorrow.', { seconds: 12, battery: '', lang: prop_('LANG', false) === 'ru' ? 'ru' : 'en' });
  Logger.log(JSON.stringify(notes, null, 2));
}

// Put any short WAV in Drive, paste its file id here and run: tests speech to text on its own
function testTranscribe() {
  const id = 'PASTE_A_DRIVE_FILE_ID';
  Logger.log(transcribe_(DriveApp.getFileById(id).getBlob()));
}
