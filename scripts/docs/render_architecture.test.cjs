// 文档绘图回归：源图一致性、PNG 尺寸、转义边界与命令行失败路径。
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { spawnSync } = require('node:child_process');
const { Diagram, microservices, clientLayers, messageFlow, deployment } = require('./render_architecture.cjs');
const root = path.resolve(__dirname, '../..');
const fixtures = [
  ['microservices', microservices, 1180],
  ['qt-client-layers', clientLayers, 1330],
  ['message-flow', messageFlow, 1310],
  ['docker-deployment', deployment, 1170],
];

for (const [name, draw, height] of fixtures) {
  test(`${name}: SVG 源图同步，PNG 为二倍尺寸`, () => {
    const base = path.join(root, 'docs/assets/architecture', name);
    const svg = fs.readFileSync(`${base}.svg`, 'utf8');
    assert.equal(draw(), svg);
    assert.match(svg, new RegExp(`viewBox="0 0 1600 ${height}"`));
    assert.match(svg, /role="img" aria-labelledby="title desc"/);
    assert.doesNotMatch(svg, /NaN|undefined|Infinity|<foreignObject|<script/);
    const png = fs.readFileSync(`${base}.png`);
    assert.equal(png.subarray(0, 8).toString('hex'), '89504e470d0a1a0a');
    assert.equal(png.toString('ascii', 12, 16), 'IHDR');
    assert.equal(png.readUInt32BE(16), 3200);
    assert.equal(png.readUInt32BE(20), height * 2);
  });
}

test('绘图文本转义 XML 保留字符，并允许空字符串', () => {
  const d = new Diagram('edge', '00', '<标题 & "测试">', '', 400);
  d.text(10, 210, 'A < B & C > D');
  const svg = d.finish('');
  assert.match(svg, /&lt;标题 &amp; &quot;测试&quot;&gt;/);
  assert.match(svg, /A &lt; B &amp; C &gt; D/);
  assert.doesNotMatch(svg, /<标题/);
});

test('非法命令参数返回非零，不修改源图', () => {
  const before = fixtures.map(([name]) => fs.readFileSync(path.join(root, 'docs/assets/architecture', `${name}.svg`)));
  const result = spawnSync(process.execPath, [path.join(__dirname, 'render_architecture.cjs'), '--invalid'], { encoding: 'utf8' });
  assert.equal(result.status, 1);
  assert.match(result.stderr, /只接受 --png 与 --check/);
  fixtures.forEach(([name], i) => assert.deepEqual(fs.readFileSync(path.join(root, 'docs/assets/architecture', `${name}.svg`)), before[i]));
});

test('README 引用四张 PNG，所有配图本地链接可解析', () => {
  const readme = fs.readFileSync(path.join(root, 'README.md'), 'utf8');
  for (const [name] of fixtures) assert.ok(readme.includes(`](docs/assets/architecture/${name}.png)`));
  const guide = fs.readFileSync(path.join(root, 'docs/readme-diagrams.md'), 'utf8');
  for (const match of guide.matchAll(/\]\(([^)#]+)(?:#[^)]*)?\)/g)) {
    if (/^https?:/.test(match[1])) continue;
    assert.ok(fs.existsSync(path.resolve(root, 'docs', match[1])), `配图说明中链接不存在：${match[1]}`);
  }
});
