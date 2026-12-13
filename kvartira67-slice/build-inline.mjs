// Bundles the slice into ONE self-contained HTML (no network, no importmap, no external files).
// The Arena preview runs pages in a sandboxed iframe without outbound requests, so everything
// must live inside this one file.
import { build } from 'esbuild';
import { readFile, writeFile, mkdir } from 'node:fs/promises';

const res = await build({
  entryPoints: ['src/main.js'],
  bundle: true, format: 'iife', target: ['es2020'], minify: true,
  write: false, legalComments: 'none', logLevel: 'warning',
});
const js = res.outputFiles[0].text.replace(/<\/script>/gi, '<\\/script>');
const html = await readFile('index.html', 'utf8');

// cut out the <script> blocks by index — no regex substitution, so '$' in the bundle can't bite
const boot = html.indexOf('<script type="importmap">');
const mod = html.indexOf('<script type="module" src="./src/main.js"></script>');
if (boot < 0 || mod < 0) throw new Error('build: expected script tags not found in index.html');
const bootEnd = html.indexOf('</script>', boot) + '</script>'.length;
const modEnd = mod + '<script type="module" src="./src/main.js"></script>'.length;

const out = html.slice(0, boot) + '<script>\n' + js + '\n</script>' + html.slice(modEnd);
if (out.includes('src="./src/main.js"') || out.includes('importmap')) throw new Error('build: bootstrap not stripped');

await mkdir('dist', { recursive: true });
await writeFile('dist/kvartira67.html', out);
await writeFile('/tmp/onefile.html', out);
console.log('built dist/kvartira67.html', (out.length / 1048576).toFixed(2) + ' MB');
