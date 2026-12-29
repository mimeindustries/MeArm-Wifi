#!/usr/bin/env node
// Builds the web page that controls MeArm over USB, into docs/. It's for the MeArm-Serial firmware, and it can be put on
// any web server that has https.
//
// It's the same page that the WiFi firmware serves, taken from the MeArm-WiFi example (web.h and data/), with a few
// changes and the files in web/ added. So run this again after updating any of those:
//
//   node tools/build-usb-page.js [folder]

'use strict';

const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const crypto = require('crypto');

const ROOT = path.join(__dirname, '..');
const EXAMPLE = path.join(ROOT, 'examples/MeArm-WiFi');
const WEB = path.join(ROOT, 'web');
const OUT = path.resolve(process.argv[2] || path.join(ROOT, 'docs'));

// ---- The files from the WiFi firmware ----

const files = new Map();   // path -> contents
const add = (name, content) => {
  if(name.endsWith('.gz')) files.set(name.slice(0, -3), zlib.gunzipSync(content));
  else files.set(name, content);
};

const header = fs.readFileSync(path.join(EXAMPLE, 'web.h'), 'utf8');
const arrays = {};
for(const [, name, bytes] of header.matchAll(/const uint8_t (\w+)\[\] PROGMEM = \{ ([^}]*) \};/g)) arrays[name] = Buffer.from(bytes.split(',').map(Number));
for(const [, name, array] of header.matchAll(/\.filename = "\/([^"]+)".*?&(\w+)\[0\]/g)) add(name, arrays[array]);

const data = path.join(EXAMPLE, 'data');
for(const f of fs.readdirSync(data, {withFileTypes: true, recursive: true})){
  const file = path.join(f.parentPath, f.name);
  if(f.isFile()) add('a/' + path.relative(data, file).split(path.sep).join('/'), fs.readFileSync(file));
}

// ---- Changes ----

// Every one of these has to be found, so that this stops if the page has changed too much for it to work
const change = (name, ...changes) => {
  let text = files.get(name).toString('utf8');
  for(const [from, to] of changes){
    if(!text.includes(from)) throw new Error('Can\'t find this in ' + name + ', so tools/build-usb-page.js needs updating: ' + from);
    text = text.replaceAll(from, () => to);
  }
  files.set(name, Buffer.from(text, 'utf8'));
};

// web/index.html goes around it
files.set('app.html', files.get('index.html'));
files.delete('index.html');
change('app.html',
  ['"/base.css"', '"base.css"'],
  ['"/base.js"', '"base.js"'],
  ['\'/BuiltinUI.js\'', '\'BuiltinUI.js\''],
  ['window.location = \'/\'', 'window.location = \'app.html\''],
  ['class="logo" href="/"', 'class="logo" href="app.html"'],
  ['Check that you are connected to its WiFi.', 'Check your internet connection.'],
  ['connected: "MeArm Connected"', 'connected: \'MeArm Connected <button class="usbDisconnect">Disconnect</button>\''],
  ['error: "Error connecting to MeArm"', 'error: "MeArm isn\'t connected"'],
  ['connecting: "Connecting to MeArm"', 'connecting: "MeArm isn\'t connected"'],
  ['error: "Not connected", connecting: "Connecting"', 'error: "Not connected", connecting: "Not connected"'],
  // web/index.html has its own message for this
  ['new LostNotice(mearm);', ''],
  // There's no WiFi to set up
  ['var wifiSettings = new ConfigMenu(\'#menu\', mearm, {deviceChoosesUpdate: true});', ''],
  ['mearm.connect(\'ws://\' + (window.hashConfig[\'m\'] || window.location.hostname) + \':8899/websocket\');', 'connectOverUSB(mearm);'],
  ['<body class="loading">', '<body class="loading"><script src="app-link.js?v=LINK_VERSION"></script>']
);
change('base.js', ['window.location="/"', 'window.location="app.html"'], ['"/?"+', '"app.html?"+']);

// Snap! comes with its authors' key for one of its map styles, which isn't ours to publish. GitHub refuses it as well
const snap = files.get('a/snap.js').toString('utf8');
files.set('a/snap.js', Buffer.from(snap.replace(/\?access_token=[\w.-]+/g, ''), 'utf8'));

// The page might not be at the top of its web server, so these can't start with a /
for(const [name, content] of files){
  if(!/\.(js|html)$/.test(name)) continue;
  const text = content.toString('utf8').replace(/(["'])\/a\//g, '$1a/');
  if(/["'`]\/(a\/|base\.|BuiltinUI)/.test(text)) throw new Error('There\'s an address in ' + name + ' that starts with a /');
  files.set(name, Buffer.from(text, 'utf8'));
}

for(const name of ['index.html', 'serial-link.js', 'app-link.js']) files.set(name, fs.readFileSync(path.join(WEB, name)));

// These change whenever the files do, so that browsers don't use old copies
const version = (names) => {
  const hash = crypto.createHash('sha256');
  for(const name of names) hash.update(name + '\0').update(files.get(name));
  return hash.digest('hex').slice(0, 8);
};
change('app.html',
  ['LINK_VERSION', version(['app-link.js'])],
  [files.get('app.html').toString('utf8').match(/window\.appsVersion="\w+"/)[0],
    'window.appsVersion="' + version([...files.keys()].filter((name) => /^(a\/|base|BuiltinUI)/.test(name))) + '"']
);
// The page's own loader has the version in it as well
const old = files.get('app.html').toString('utf8').match(/"\?v=(\w+)"/);
if(old) change('app.html', [old[0], '"?v="+window.appsVersion']);
change('index.html', ['src="serial-link.js"', 'src="serial-link.js?v=' + version(['serial-link.js']) + '"']);
// Stops GitHub Pages from processing the files
files.set('.nojekyll', Buffer.alloc(0));

// ---- Write them ----

fs.rmSync(OUT, {recursive: true, force: true});
for(const [name, content] of files){
  const file = path.join(OUT, name);
  fs.mkdirSync(path.dirname(file), {recursive: true});
  fs.writeFileSync(file, content);
}
console.log('Written ' + files.size + ' files to ' + OUT);
