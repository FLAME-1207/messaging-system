// README 架构图的单一绘图源；仅依赖 Node.js，导出 PNG 时额外使用 sharp。
// node scripts/docs/render_architecture.cjs [--png] [--check]
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');

const OUT = path.resolve(__dirname, '../../docs/assets/architecture');
const C = {
  bg: '#f6f8fb', ink: '#152b40', muted: '#52687b', border: '#d9e2eb',
  white: '#ffffff', navy: '#132d42', green: '#087f68', mint: '#e4f5ee',
  blue: '#2862a6', ice: '#eaf1fb', purple: '#7253a5', lilac: '#f0ecf8',
  amber: '#915b17', sand: '#fff2de', wire: '#6e879c', faint: '#b7c7d5',
};
const esc = s => String(s).replaceAll('&', '&amp;').replaceAll('<', '&lt;').replaceAll('>', '&gt;').replaceAll('"', '&quot;');

class Diagram {
  constructor(name, number, title, subtitle, height) {
    this._name = name;
    this._height = height;
    this._parts = [
      `<svg xmlns="http://www.w3.org/2000/svg" width="1600" height="${height}" viewBox="0 0 1600 ${height}" role="img" aria-labelledby="title desc">`,
      `<title id="title">${esc(title)}</title><desc id="desc">${esc(subtitle)}</desc>`,
      '<defs>',
      ...['wire', 'green', 'blue', 'purple'].map(k => `<marker id="${k}" markerWidth="9" markerHeight="9" refX="8" refY="4.5" orient="auto-start-reverse" markerUnits="userSpaceOnUse"><path d="M0,0 L9,4.5 L0,9 Z" fill="${C[k]}"/></marker>`),
      '</defs>',
      '<g font-family="Microsoft YaHei, Noto Sans CJK SC, sans-serif">',
    ];
    this.rect(0, 0, 1600, height, C.bg, 'none', 0);
    this.rect(56, 48, 6, 28, C.green, 'none', 3);
    this.text(78, 70, `MESSAGING SYSTEM  /  ${number}`, 20, C.green, 700);
    this.text(56, 128, title, 44, C.ink, 700);
    this.text(56, 166, subtitle, 22, C.muted);
  }
  rect(x, y, w, h, fill = C.white, stroke = C.border, r = 16) {
    this._parts.push(`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${fill}" stroke="${stroke}" stroke-width="1.5"/>`);
  }
  text(x, y, value, size = 22, color = C.ink, weight = 400, anchor = 'start') {
    this._parts.push(`<text x="${x}" y="${y}" font-size="${size}" fill="${color}" font-weight="${weight}" text-anchor="${anchor}">${esc(value)}</text>`);
  }
  lines(x, y, values, size = 22, color = C.muted, step = 32) {
    values.forEach((s, i) => this.text(x, y + i * step, s, size, color));
  }
  line(points, color = 'wire', dashed = false, arrow = true, both = false) {
    const d = points.map((p, i) => `${i ? 'L' : 'M'}${p[0]},${p[1]}`).join(' ');
    this._parts.push(`<path d="${d}" fill="none" stroke="${C[color]}" stroke-width="2.5" stroke-linejoin="round"${dashed ? ' stroke-dasharray="7 6"' : ''}${arrow ? ` marker-end="url(#${color})"` : ''}${both ? ` marker-start="url(#${color})"` : ''}/>`);
  }
  dot(x, y, color = C.wire) {
    this._parts.push(`<circle cx="${x}" cy="${y}" r="4" fill="${color}"/>`);
  }
  card(x, y, w, h, title, lines = [], options = {}) {
    const { fill = C.white, accent = C.green, size = 27, dark = false } = options;
    this.rect(x, y, w, h, fill, dark ? fill : C.border);
    this.rect(x + 20, y + 23, 4, 26, accent, 'none', 2);
    this.text(x + 38, y + 45, title, size, dark ? C.white : C.ink, 700);
    this.lines(x + 24, y + 83, lines, 22, dark ? '#c7d8e5' : C.muted, 32);
  }
  finish(note) {
    this.line([[56, this._height - 64], [1544, this._height - 64]], 'faint', false, false);
    this.text(56, this._height - 29, note, 19, C.muted);
    this.text(1544, this._height - 29, 'C++17  ·  Qt 6  ·  Protobuf', 19, C.muted, 400, 'end');
    return this._parts.join('\n') + '\n</g>\n</svg>\n';
  }
}

function microservices() {
  const d = new Diagram('microservices', '01', '七个业务服务，一套即时通讯系统',
    '客户端统一访问网关；内部使用 brpc / Protobuf，数据与基础设施按职责拆分。', 1180);
  d.card(56, 212, 322, 144, 'Qt 桌面客户端', ['界面、业务状态与本地设备', '不直连数据库或内部 RPC'], { fill: C.navy, dark: true, accent: '#58d5ad' });
  d.card(638, 212, 554, 144, 'Gateway · 统一网关', ['HTTP 接入 / Session 鉴权 / RPC 转发', 'WebSocket 连接与实时通知'], { fill: C.navy, dark: true, accent: '#58d5ad' });
  d.card(1260, 212, 284, 144, 'Etcd', ['RPC 服务注册', '调用方发现服务节点'], { fill: C.lilac, accent: C.purple });
  d.line([[378, 258], [638, 258]], 'green');
  d.text(508, 244, 'HTTP / Protobuf', 21, C.green, 600, 'middle');
  d.line([[638, 317], [378, 317]], 'blue');
  d.text(508, 302, 'WebSocket 通知', 21, C.blue, 600, 'middle');
  d.line([[1260, 284], [1192, 284]], 'purple', true);

  d.rect(56, 420, 1488, 216, '#edf3f7', C.border, 20);
  d.text(80, 453, '业务 RPC 层', 20, C.muted, 700);
  d.text(1520, 453, '6 个 RPC 服务 · 独立进程', 20, C.muted, 400, 'end');
  d.line([[915, 356], [915, 390]], 'green', false, false);
  d.line([[194, 390], [1406, 390]], 'green', false, false);
  const services = [
    ['用户', 'User', '账号 / 资料 / 验证码'],
    ['好友', 'Friend', '关系 / 申请 / 群会话'],
    ['文件', 'File', '头像 / 图片 / 附件'],
    ['语音', 'Speech', '语音转文字接口'],
    ['消息转发', 'Message Transmit', '消息组装 / 接收者'],
    ['消息存储', 'Message Storage', '落库 / 历史 / 搜索'],
  ];
  services.forEach(([title, en, body], i) => {
    const x = 80 + i * 242.4;
    d.line([[x + 114, 390], [x + 114, 420]], 'green');
    d.rect(x, 472, 228, 140, C.white);
    d.text(x + 18, 512, title, 28, C.ink, 700);
    d.text(x + 18, 544, en, 21, C.green, 600);
    d.text(x + 18, 583, body, 19, C.muted);
  });
  d.line([[1402, 356], [1519, 356], [1519, 420]], 'purple', true, true, true);
  d.text(1104, 380, 'brpc + Protobuf', 20, C.green);

  d.text(56, 689, '数据与消息基础设施', 28, C.ink, 700);
  d.text(1544, 689, '下列调用方对应当前实现，并非所有服务共享全部依赖', 20, C.muted, 400, 'end');
  d.card(56, 716, 354, 174, 'MySQL / ODB', ['账号、关系、会话与消息', 'User · Friend', 'Transmit · Storage'], { accent: C.blue });
  d.card(434, 716, 354, 174, 'Redis', ['Session / 在线状态 / 验证码', 'Gateway · User'], { accent: C.blue });
  d.card(812, 716, 354, 174, 'Elasticsearch', ['用户索引与文字消息检索', 'User · Friend · Storage'], { accent: C.blue });
  d.card(1190, 716, 354, 174, 'RabbitMQ', ['消息异步传递', 'Transmit → Storage'], { accent: C.blue });
  d.card(56, 925, 722, 136, '文件服务 → 本地文件存储', ['文件字节写入配置目录；MySQL 记录附件元数据与 file_id。'], { fill: C.mint, size: 25 });
  d.card(802, 925, 742, 136, '外部能力通过接口隔离', ['短信发送与语音识别默认使用可替换的模拟实现。'], { fill: C.sand, accent: C.amber, size: 25 });
  return d.finish('实线：请求 / 通知入口   ·   虚线：注册发现   ·   省略部分服务间 RPC，详见消息流转图');
}

function clientLayers() {
  const d = new Diagram('qt-client-layers', '02', 'Qt 客户端：界面、状态与网络解耦',
    'HTTP 负责业务请求；WebSocket 负责异步通知，两条通道汇合到控制器和展示模型。', 1330);
  d.card(56, 206, 1488, 112, 'main.cpp · 组合根', ['构造 API、控制器、通知路由与传输实现，通过构造参数注入 AppWindow。'], { fill: C.navy, dark: true, accent: '#58d5ad', size: 27 });
  d.card(56, 352, 1488, 124, '01   界面与展示模型', ['AppWindow / 各业务页面与对话框    ·    ChatSessionListModel / MessageListModel    ·    消息委托'], { fill: C.white });
  d.line([[420, 476], [420, 529]], 'green', false, true, true);
  d.text(452, 510, '用户操作 / Qt 信号与模型更新', 21, C.green);
  d.card(56, 530, 1488, 145, '02   控制器与业务状态', [
    'Auth · Profile · Friend · Session · Message · MessageHistory · Attachment · Voice',
    '管理异步请求、会话状态与界面更新；Voice 通过 QtAudioDeviceService 录音 / 播放。',
  ]);
  d.text(56, 718, '业务请求 ↓', 22, C.green, 700);
  d.text(986, 718, '实时通知 ↑', 22, C.blue, 700);
  d.line([[484, 675], [484, 744]], 'green');
  d.line([[1265, 744], [1265, 675]], 'blue');

  d.card(56, 744, 856, 136, '03   业务接口与 API 实现', [
    'UserApi · FriendApi · SessionApi · MessageApi · FileApi · SpeechApi',
    '通过 Service 接口提供业务能力，可注入测试替身。',
  ], { fill: C.mint, size: 25 });
  d.card(986, 744, 558, 136, 'Notification Routers', ['好友 / 会话 / 消息事件分别路由', '交给对应控制器处理'], { fill: C.ice, accent: C.blue, size: 25 });
  d.line([[484, 880], [484, 920]], 'green');
  d.line([[1265, 920], [1265, 880]], 'blue');
  d.card(56, 920, 856, 106, '04   ProtobufHttpClient', ['序列化、请求关联、超时与响应校验'], { fill: C.mint, size: 25 });
  d.card(986, 920, 558, 106, 'RealtimeController', ['连接 → 首帧 Session 鉴权 → Ready'], { fill: C.ice, accent: C.blue, size: 25 });
  d.line([[484, 1026], [484, 1064]], 'green');
  d.line([[1265, 1064], [1265, 1026]], 'blue');
  d.card(56, 1064, 856, 104, '05   QtHttpTransport', ['HttpTransport 接口 / QNetworkAccessManager'], { fill: C.mint, size: 25 });
  d.card(986, 1064, 558, 104, 'QtWebSocketTransport', ['WebSocketTransport 接口 / QWebSocket'], { fill: C.ice, accent: C.blue, size: 25 });
  d.line([[484, 1168], [484, 1204]], 'green');
  d.line([[1265, 1204], [1265, 1168]], 'blue');
  d.rect(56, 1204, 1488, 46, C.navy, C.navy, 12);
  d.text(484, 1235, 'Gateway HTTP · Protobuf 请求 / 响应', 22, C.white, 600, 'middle');
  d.text(1265, 1235, 'Gateway WebSocket · NotifyMessage', 22, C.white, 600, 'middle');
  return d.finish('共享支持：AppConfig · 内存 Session · PrivacyLogger   |   箭头突出主请求 / 通知方向');
}

function messageFlow() {
  const d = new Diagram('message-flow', '03', '一条消息的两条路径：实时通知与异步存储',
    '网关尽力通知在线接收者，存储服务异步消费消息；客户端再通过查询确认同步结果。', 1310);
  d.card(56, 216, 356, 164, '发送方客户端', ['NewMessageReq', '内容 + Session + 会话 ID', 'HTTP / Protobuf']);
  d.card(500, 216, 406, 164, 'Gateway', ['Redis 校验 Session', '覆盖可信 user_id', '转发内部 RPC']);
  d.card(994, 216, 550, 164, 'Message Transmit', ['生成 MessageInfo / 查询会话成员', '发布 RabbitMQ；返回消息与目标', 'User 资料 + MySQL 成员表']);
  d.line([[412, 278], [500, 278]], 'green');
  d.line([[906, 264], [994, 264]], 'green');
  d.text(950, 248, 'brpc', 18, C.green, 600, 'middle');
  d.line([[994, 342], [906, 342]], 'green');
  d.text(950, 327, '返回', 18, C.green, 600, 'middle');

  d.rect(56, 470, 676, 684, '#edf6f2', C.border, 20);
  d.rect(786, 470, 758, 684, '#edf2fa', C.border, 20);
  d.text(84, 516, 'A   在线通知与请求响应', 28, C.green, 700);
  d.text(814, 516, 'B   异步持久化', 28, C.blue, 700);
  d.line([[703, 380], [703, 425], [394, 425], [394, 548]], 'green');
  d.text(84, 452, 'RPC 返回成功后', 21, C.green);
  d.line([[1269, 380], [1269, 424], [1165, 424], [1165, 548]], 'blue');
  d.text(1375, 445, '异步消费', 21, C.blue);

  d.card(84, 548, 620, 120, 'Gateway 处理转发结果', ['去重目标，跳过发送者，尽力推送完整消息。'], { size: 26 });
  d.line([[394, 668], [394, 703]], 'green', false, false);
  d.line([[239, 703], [548, 703]], 'green', false, false);
  d.line([[239, 703], [239, 739]], 'green');
  d.line([[548, 703], [548, 739]], 'green');
  d.card(84, 739, 296, 164, '发送方', ['HTTP 响应', '已提交 ≠ 已落库', '不依赖自身 WS 回显'], { size: 26 });
  d.card(404, 739, 300, 164, '在线接收方', ['WebSocket 通知', '控制器接收并展示', '离线用户不实时推送'], { accent: C.blue, size: 26 });
  d.line([[232, 903], [232, 968]], 'green');
  d.card(84, 968, 620, 158, '客户端重新读取消息', ['客户端 → Gateway → Message Storage', '最近消息 / 历史消息 / 关键词搜索', '刷新或重新进入会话可验证存储结果。'], { fill: C.mint, size: 26 });

  d.card(814, 548, 702, 96, 'RabbitMQ', ['Message Transmit 发布序列化消息'], { accent: C.blue, size: 26 });
  d.line([[1165, 644], [1165, 688]], 'blue');
  d.card(814, 688, 702, 96, 'Message Storage', ['消费、反序列化并检查消息内容'], { accent: C.blue, size: 26 });
  d.line([[1165, 784], [1165, 812]], 'blue', false, false);
  d.line([[979, 812], [1346, 812]], 'blue', false, false);
  d.line([[979, 812], [979, 844]], 'blue');
  d.line([[1346, 812], [1346, 844]], 'blue');
  d.card(814, 844, 330, 119, '文字消息', ['先写 Elasticsearch 索引'], { accent: C.blue, size: 25 });
  d.card(1170, 844, 346, 119, '图片 / 文件 / 语音', ['先由 File 保存附件字节'], { accent: C.blue, size: 25 });
  d.line([[979, 963], [979, 990], [1165, 990]], 'blue', false, false);
  d.line([[1346, 963], [1346, 990], [1165, 990]], 'blue', false, false);
  d.line([[1165, 990], [1165, 1018]], 'blue');
  d.card(814, 1018, 702, 108, 'MySQL · 消息记录', ['内容或 file_id / 会话 / 发送者 / 时间等元数据'], { fill: C.ice, accent: C.blue, size: 26 });
  d.rect(56, 1180, 1488, 45, C.sand, 'none', 12);
  d.text(80, 1211, '当前边界：通知与落库没有完成顺序保证；HTTP 成功不代表消息已持久化，也不是可靠投递承诺。', 22, C.amber);
  return d.finish('展示当前成功路径；索引 / 附件处理失败会中断本次持久化。');
}

function deployment() {
  const d = new Diagram('docker-deployment', '04', 'Docker 部署：入口隔离与数据持久化',
    '默认完整栈：7 个业务容器 + 5 个基础组件；远程桌面测试通过 SSH 本地转发访问回环网关。', 1170);
  d.card(56, 216, 360, 152, 'Windows / Qt 客户端', ['本机 HTTP / WebSocket', '通过 SSH 隧道访问服务器'], { fill: C.navy, dark: true, accent: '#58d5ad', size: 25 });
  d.rect(512, 216, 1032, 660, C.white, C.border, 24);
  d.text(540, 262, 'Ubuntu 主机 · Docker Compose', 28, C.ink, 700);
  d.text(1516, 262, '12 个容器', 22, C.green, 700, 'end');
  d.rect(540, 296, 976, 100, C.navy, C.navy);
  d.text(568, 333, '宿主机回环端口', 25, C.white, 700);
  d.text(568, 371, '127.0.0.1:9000 → HTTP    |    127.0.0.1:9001 → WebSocket', 23, '#c7d8e5');
  d.line([[416, 326], [540, 326]], 'green');
  d.text(478, 307, 'SSH', 20, C.green, 700, 'middle');

  d.rect(540, 440, 294, 246, C.mint);
  d.text(564, 478, 'im_edge', 24, C.green, 700);
  d.text(564, 509, '仅 Gateway 接入', 21, C.muted);
  d.card(560, 534, 254, 122, 'Gateway', ['9000 / 9001', '同时接入内部网络'], { size: 25 });
  d.line([[687, 396], [687, 418], [797, 418], [797, 534]], 'green');
  // 连线在网络标签旁进入网关，不覆盖标签文字。
  d.rect(882, 440, 634, 378, C.ice);
  d.text(906, 478, 'im_internal', 24, C.blue, 700);
  d.text(1492, 478, 'internal: true', 22, C.blue, 400, 'end');
  d.card(906, 508, 586, 134, '六个 RPC 业务服务', ['User · Friend · File · Speech', 'Message Transmit · Message Storage'], { accent: C.blue, size: 26 });
  d.line([[814, 582], [906, 582]], 'blue', false, true, true);
  d.card(906, 666, 586, 128, '五个基础组件 · 按职责访问', ['Etcd · MySQL · Redis', 'Elasticsearch · RabbitMQ'], { accent: C.blue, size: 25 });
  d.text(540, 735, '内部服务与数据库', 23, C.ink, 700);
  d.text(540, 770, '不发布宿主机端口', 23, C.muted);
  d.text(540, 850, '七个业务容器共享运行时镜像；健康检查 + 6 个 RPC 注册验证。', 22, C.muted);

  d.card(56, 420, 360, 192, '默认访问边界', ['无需开放公网 9000 / 9001', 'SSH 隧道转发到回环地址', '此图不包含独立的', '公网 HTTPS 入口方案'], { fill: C.white, size: 25 });
  d.card(56, 662, 360, 196, '配置与 Secrets', ['环境文件控制路径与身份', '业务密钥只读注入容器', '密钥不进入 Git', '与数据挂载目录分离'], { fill: C.sand, accent: C.amber, size: 25 });

  d.line([[1168, 876], [1168, 918]], 'blue');
  d.rect(512, 918, 1032, 146, C.mint);
  d.text(540, 958, '宿主机持久化目录 · Bind Mount', 28, C.ink, 700);
  d.lines(540, 996, ['MySQL / Redis / Etcd / Elasticsearch 数据与插件 / RabbitMQ / 文件数据', '保留原有数据与 UID/GID；迁移前备份，容器重建不等于数据删除。'], 22);
  d.card(56, 918, 360, 146, '数据与镜像分离', ['运行时镜像可重新构建', '数据、配置和备份独立管理'], { fill: C.white, size: 25 });
  return d.finish('按 deploy/compose.yaml 的默认配置绘制；端口值采用仓库默认值。');
}

async function main() {
  const args = process.argv.slice(2);
  assert(args.every(x => ['--png', '--check'].includes(x)), '只接受 --png 与 --check');
  const check = args.includes('--check');
  const png = args.includes('--png');
  const sharp = png ? require('sharp') : null;
  const diagrams = [
    ['microservices', microservices()],
    ['qt-client-layers', clientLayers()],
    ['message-flow', messageFlow()],
    ['docker-deployment', deployment()],
  ];
  if (!check) fs.mkdirSync(OUT, { recursive: true });
  for (const [name, svg] of diagrams) {
    const file = path.join(OUT, `${name}.svg`);
    if (check) assert.equal(fs.readFileSync(file, 'utf8'), svg, `${name}: SVG 与绘图源不同步`);
    else fs.writeFileSync(file, svg, 'utf8');
    if (png) {
      const raster = path.join(OUT, `${name}.png`);
      if (check) {
        const meta = await sharp(raster).metadata();
        const expected = await sharp(Buffer.from(svg)).metadata();
        assert.equal(meta.width, expected.width * 2, `${name}: PNG 宽度不符`);
        assert.equal(meta.height, expected.height * 2, `${name}: PNG 高度不符`);
      } else {
        await sharp(Buffer.from(svg), { density: 144 }).png().toFile(raster);
      }
    }
    console.log(`${check ? 'CHECKED' : 'RENDERED'} ${name}${png ? ' (SVG + PNG)' : ' (SVG)'}`);
  }
}

module.exports = { Diagram, microservices, clientLayers, messageFlow, deployment };
if (require.main === module) {
  main().catch(error => { console.error(error.message); process.exitCode = 1; });
}
