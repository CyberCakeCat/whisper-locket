// Minimal static renderer for the design-canvas components (.dc.html).
// Usage: node dc_render.js <Name> '<props json>' > out.html
const fs = require('fs');
const path = require('path');
const SRC = path.join(__dirname, 'src');

class DCLogic {
  constructor(props) { this.props = props || {}; this.state = {}; }
  setState() {}
}

const styles = new Set();

function evalIn(expr, scope) {
  const keys = Object.keys(scope).filter((k) => /^[A-Za-z_$][\w$]*$/.test(k));
  const fn = new Function(...keys, 'return (' + expr + ');');
  return fn(...keys.map((k) => scope[k]));
}

function parseAttrs(s) {
  const out = {};
  const re = /([\w-]+)="([^"]*)"/g;
  let m;
  while ((m = re.exec(s))) out[m[1]] = m[2];
  return out;
}

function render(name, given, scopeExtra) {
  const file = fs.readFileSync(path.join(SRC, name + '.dc.html'), 'utf8');
  const helmet = (file.match(/<helmet>([\s\S]*?)<\/helmet>/) || [, ''])[1];
  (helmet.match(/<style>[\s\S]*?<\/style>/g) || []).forEach((st) => styles.add(st.replace(/body\{[^}]*\}/, '')));
  const propsDef = JSON.parse((file.match(/data-props='([^']*)'/) || [, '{}'])[1]);
  const props = {};
  for (const [k, v] of Object.entries(propsDef)) if (!k.startsWith('$') && 'default' in v) props[k] = v.default;
  Object.assign(props, given || {});
  const cls = (file.match(/<script type="text\/x-dc"[^>]*>([\s\S]*?)<\/script>/) || [, ''])[1];
  let vals = {};
  if (cls.trim()) {
    const Component = new Function('DCLogic', cls + '\nreturn Component;')(DCLogic);
    const inst = new Component(props);
    inst.props = props;
    vals = inst.renderVals ? inst.renderVals() : {};
  }
  const scope = Object.assign({}, props, vals, scopeExtra || {}, { props });
  let body = (file.match(/<x-dc>([\s\S]*?)<\/x-dc>/) || [, ''])[1].replace(/<helmet>[\s\S]*?<\/helmet>/, '');
  body = body.replace(/<sc-for list="\{\{(.+?)\}\}" as="(\w+)"[^>]*>([\s\S]*?)<\/sc-for>/g, (_, expr, as, inner) => {
    const list = evalIn(expr, scope) || [];
    return list.map((item) => fill(inner, Object.assign({}, scope, { [as]: item }))).join('');
  });
  return fill(body, scope);
}

function fill(html, scope) {
  html = html.replace(/<dc-import ([^>]*)><\/dc-import>/g, (_, attrs) => {
    const a = parseAttrs(attrs);
    const name = a.name;
    const p = {};
    for (const [k, v] of Object.entries(a)) {
      if (k === 'name' || k.startsWith('hint-')) continue;
      const m = v.match(/^\{\{(.+)\}\}$/);
      p[k] = m ? evalIn(m[1], scope) : v;
    }
    return render(name, p);
  });
  return html.replace(/\{\{(.+?)\}\}/g, (_, expr) => {
    const v = evalIn(expr, scope);
    return v === undefined || v === null ? '' : String(v);
  });
}

const [, , name, propsJson] = process.argv;
const body = render(name, propsJson ? JSON.parse(propsJson) : {});
const font = (w) => `@font-face{font-family:'Doto';font-weight:${w};src:url('file://${__dirname}/package/files/doto-latin-${w}-normal.woff2') format('woff2');}`;
process.stdout.write(`<!doctype html><html><head><meta charset="utf-8"><style>${font(600)}${font(800)}${font(900)}body{margin:0;background:transparent}</style>${[...styles].join('\n')}</head><body><div id="root" style="display:inline-block">${body}</div></body></html>`);
